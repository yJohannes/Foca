#include "pch.h"
#include "RpcServer.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <thread>

#include "Core/Log.h"

namespace Foca::Ipc
{
    using Json = RpcServer::Json;

    namespace
    {
        constexpr size_t max_header_bytes = 8 * 1024;
        constexpr size_t max_body_bytes = 16 * 1024 * 1024;
        constexpr DWORD write_timeout_ms = 500;

        /// Pulls one "Content-Length: N\r\n\r\n<body>" frame out of `buffer`.
        /// Returns false if more data is needed. Throws on a malformed header (caller drops the client).
        bool TryExtractFrame(std::string& buffer, std::string& body)
        {
            const size_t header_end = buffer.find("\r\n\r\n");
            if (header_end == std::string::npos)
            {
                if (buffer.size() > max_header_bytes)
                    throw std::runtime_error("header too large");
                return false;
            }

            std::string header = buffer.substr(0, header_end);
            std::transform(header.begin(), header.end(), header.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

            constexpr char header_name[] = "content-length:";
            const size_t key = header.find(header_name);
            if (key == std::string::npos)
                throw std::runtime_error("missing Content-Length");

            const size_t length = std::strtoull(header.c_str() + key + sizeof(header_name) - 1, nullptr, 10);
            if (length > max_body_bytes)
                throw std::runtime_error("message too large");

            const size_t total = header_end + 4 + length;
            if (buffer.size() < total)
                return false;

            body.assign(buffer, header_end + 4, length);
            buffer.erase(0, total);
            return true;
        }

        std::string Dump(const Json& j)
        {
            // 'replace' so a stray invalid UTF-8 byte never throws.
            return j.dump(-1, ' ', false, Json::error_handler_t::replace);
        }
    }

    RpcServer::RpcServer(std::wstring pipe_name)
        : pipe_name_(std::wstring(LR"(\\.\pipe\)") + std::move(pipe_name))
    {
        stop_event_ = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        write_event_ = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }

    RpcServer::~RpcServer()
    {
        Stop();
        ::CloseHandle(stop_event_);
        ::CloseHandle(write_event_);
    }

    void RpcServer::Register(std::string name, Method handler)
    {
        methods_[std::move(name)] = std::move(handler);
    }

    bool RpcServer::Start()
    {
        if (running_.exchange(true))
            return true;

        ::ResetEvent(stop_event_);
        thread_ = std::thread(&RpcServer::ThreadProc, this);
        return true;
    }

    void RpcServer::Stop()
    {
        if (!running_.exchange(false))
            return;

        ::SetEvent(stop_event_);

        if (thread_.joinable())
            thread_.join();
    }

    // ------------------------------------------------------------------
    // Server thread: accept one client at a time
    // ------------------------------------------------------------------

    void RpcServer::ThreadProc()
    {
        FOCA_LOG_INFO("RPC pipe thread started.");

        HANDLE connect_event = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        HANDLE read_event = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);

        while (running_)
        {
            HANDLE pipe = ::CreateNamedPipeW(
                pipe_name_.c_str(),
                PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,   // overlapped: reads and writes can overlap
                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                1,           // one GUI per overlay
                64 * 1024,
                64 * 1024,
                0,
                nullptr);    // TODO: SECURITY_ATTRIBUTES if the overlay is elevated and the GUI is not

            if (pipe == INVALID_HANDLE_VALUE)
            {
                FOCA_LOG_ERROR("CreateNamedPipe failed: {}", static_cast<uint32_t>(::GetLastError()));
                ::WaitForSingleObject(stop_event_, 1000);
                continue;
            }

            if (WaitForClient(pipe, connect_event))
            {
                FOCA_LOG_INFO("Client connected.");
                Session(pipe, read_event);
                FOCA_LOG_INFO("Client session ended.");
            }

            // Disconnecting discards what the client hasn't read yet. When stopping, only close
            // the pipe, so the client still gets the last message.
            if (running_)
                ::DisconnectNamedPipe(pipe);

            ::CloseHandle(pipe);
        }

        ::CloseHandle(connect_event);
        ::CloseHandle(read_event);

        FOCA_LOG_INFO("RPC pipe thread stopped.");
    }

    bool RpcServer::WaitForClient(HANDLE pipe, HANDLE connect_event)
    {
        OVERLAPPED ov{};
        ov.hEvent = connect_event;
        ::ResetEvent(connect_event);

        if (::ConnectNamedPipe(pipe, &ov))
            return true;

        switch (::GetLastError())
        {
        case ERROR_PIPE_CONNECTED:
            return true;

        case ERROR_IO_PENDING:
        {
            HANDLE handles[] = { connect_event, stop_event_ };
            if (::WaitForMultipleObjects(2, handles, FALSE, INFINITE) == WAIT_OBJECT_0)
                return true;

            ::CancelIoEx(pipe, &ov);
            DWORD ignored = 0;
            ::GetOverlappedResult(pipe, &ov, &ignored, TRUE);
            return false;
        }

        default:
            FOCA_LOG_WARN("ConnectNamedPipe failed: {}", static_cast<uint32_t>(::GetLastError()));
            ::WaitForSingleObject(stop_event_, 250);
            return false;
        }
    }

    // ------------------------------------------------------------------
    // One client session: read frames, dispatch
    // ------------------------------------------------------------------

    void RpcServer::Session(HANDLE pipe, HANDLE read_event)
    {
        {
            std::lock_guard lock(write_mutex_);
            pipe_ = pipe;
            drop_client_ = false;
        }
        connected_ = true;

        try
        {
            std::string pending;
            char chunk[4096];

            for (;;)
            {
                DWORD read = 0;
                if (!ReadSome(pipe, read_event, chunk, sizeof(chunk), read))
                    break;   // client closed, error, or stopping

                pending.append(chunk, read);

                std::string body;
                while (TryExtractFrame(pending, body))
                    HandleMessage(body);

                if (drop_client_)
                    break;
            }
        }
        catch (const std::exception& e)
        {
            FOCA_LOG_WARN("Protocol error, dropping client: {}", e.what());
        }

        connected_ = false;
        std::lock_guard lock(write_mutex_);
        pipe_ = nullptr;
    }

    bool RpcServer::ReadSome(HANDLE pipe, HANDLE read_event, char* buffer, DWORD capacity, DWORD& read)
    {
        OVERLAPPED ov{};
        ov.hEvent = read_event;
        ::ResetEvent(read_event);

        if (!::ReadFile(pipe, buffer, capacity, nullptr, &ov))
        {
            if (::GetLastError() != ERROR_IO_PENDING)
                return false;

            HANDLE handles[] = { read_event, stop_event_ };
            if (::WaitForMultipleObjects(2, handles, FALSE, INFINITE) != WAIT_OBJECT_0)
            {
                ::CancelIoEx(pipe, &ov);
                ::GetOverlappedResult(pipe, &ov, &read, TRUE);
                return false;
            }
        }

        return ::GetOverlappedResult(pipe, &ov, &read, FALSE) && read > 0;
    }

    // ------------------------------------------------------------------
    // JSON-RPC 2.0
    // ------------------------------------------------------------------

    void RpcServer::HandleMessage(const std::string& body)
    {
        FOCA_LOG_TRACE("RPC <- {}", body);

        Json msg = Json::parse(body, nullptr, /*allow_exceptions*/ false);
        if (msg.is_discarded() || !msg.is_object())
        {
            SendError(nullptr, -32700, "Parse error");
            return;
        }

        // We never send requests, so anything without "method" (a response) is ignored.
        auto method_it = msg.find("method");
        if (method_it == msg.end() || !method_it->is_string())
            return;

        const bool is_request = msg.contains("id");   // no id => notification, no reply
        const Json id = is_request ? msg["id"] : Json(nullptr);
        const std::string name = method_it->get<std::string>();

        auto handler = methods_.find(name);
        if (handler == methods_.end())
        {
            if (is_request) SendError(id, -32601, "Method not found: " + name);
            return;
        }

        try
        {
            Json result = handler->second(msg.value("params", Json::array()));

            if (is_request)
                WriteFrame(Dump({ { "jsonrpc", "2.0" }, { "id", id }, { "result", result } }));
        }
        catch (const std::exception& e)
        {
            FOCA_LOG_WARN("RPC method '{}' failed: {}", name, e.what());
            if (is_request) SendError(id, -32603, e.what());
        }
    }

    void RpcServer::SendError(const Json& id, int code, const std::string& message)
    {
        WriteFrame(Dump({
            { "jsonrpc", "2.0" },
            { "id", id },
            { "error", { { "code", code }, { "message", message } } } }));
    }

    bool RpcServer::Notify(const std::string& method, const Json& params)
    {
        return WriteFrame(Dump({ { "jsonrpc", "2.0" }, { "method", method }, { "params", params } }));
    }

    bool RpcServer::WriteFrame(const std::string& body)
    {
        FOCA_LOG_TRACE("RPC -> {}", body);

        const std::string frame = "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;

        std::lock_guard lock(write_mutex_);
        if (!pipe_)
            return false;

        OVERLAPPED ov{};
        ov.hEvent = write_event_;
        ::ResetEvent(write_event_);

        DWORD written = 0;
        if (!::WriteFile(pipe_, frame.data(), static_cast<DWORD>(frame.size()), nullptr, &ov))
        {
            if (::GetLastError() != ERROR_IO_PENDING)
            {
                drop_client_ = true;
                return false;
            }

            if (::WaitForSingleObject(write_event_, write_timeout_ms) != WAIT_OBJECT_0)
            {
                // GUI is not draining the pipe: cancel everything so the reader wakes up and ends the session.
                FOCA_LOG_WARN("Client too slow; dropping it.");
                drop_client_ = true;
                ::CancelIoEx(pipe_, nullptr);
                ::GetOverlappedResult(pipe_, &ov, &written, TRUE);
                return false;
            }
        }

        if (!::GetOverlappedResult(pipe_, &ov, &written, FALSE) || written != frame.size())
        {
            drop_client_ = true;
            return false;
        }
        return true;
    }
}
