#include "pch.h"
#include "RpcServer.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <thread>

#include "Core/Log.h"

namespace Foca::IPC
{
    using Json = RpcServer::Json;

    namespace
    {
        constexpr size_t kMaxHeaderBytes = 8 * 1024;
        constexpr size_t kMaxBodyBytes = 16 * 1024 * 1024;
        constexpr DWORD kWriteTimeoutMs = 500;

        /// Pulls one "Content-Length: N\r\n\r\n<body>" frame out of `buffer`.
        /// Returns false if more data is needed. Throws on a malformed header (caller drops the client).
        bool TryExtractFrame(std::string& buffer, std::string& body)
        {
            const size_t headerEnd = buffer.find("\r\n\r\n");
            if (headerEnd == std::string::npos)
            {
                if (buffer.size() > kMaxHeaderBytes)
                    throw std::runtime_error("header too large");
                return false;
            }

            std::string header = buffer.substr(0, headerEnd);
            std::transform(header.begin(), header.end(), header.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

            constexpr char kKey[] = "content-length:";
            const size_t key = header.find(kKey);
            if (key == std::string::npos)
                throw std::runtime_error("missing Content-Length");

            const size_t length = std::strtoull(header.c_str() + key + sizeof(kKey) - 1, nullptr, 10);
            if (length > kMaxBodyBytes)
                throw std::runtime_error("message too large");

            const size_t total = headerEnd + 4 + length;
            if (buffer.size() < total)
                return false;

            body.assign(buffer, headerEnd + 4, length);
            buffer.erase(0, total);
            return true;
        }

        std::string Dump(const Json& j)
        {
            // 'replace' so a stray invalid UTF-8 byte never throws.
            return j.dump(-1, ' ', false, Json::error_handler_t::replace);
        }
    }

    RpcServer::RpcServer(std::wstring pipeName)
        : m_pipeName(std::wstring(LR"(\\.\pipe\)") + std::move(pipeName))
    {
        m_stopEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        m_writeEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }

    RpcServer::~RpcServer()
    {
        Stop();
        ::CloseHandle(m_stopEvent);
        ::CloseHandle(m_writeEvent);
    }

    void RpcServer::Register(std::string name, Method handler)
    {
        m_methods[std::move(name)] = std::move(handler);
    }

    bool RpcServer::Start()
    {
        if (m_running.exchange(true))
            return true;

        ::ResetEvent(m_stopEvent);
        m_thread = std::thread(&RpcServer::ThreadProc, this);
        return true;
    }

    void RpcServer::Stop()
    {
        if (!m_running.exchange(false))
            return;

        ::SetEvent(m_stopEvent);

        if (m_thread.joinable())
            m_thread.join();
    }

    // ------------------------------------------------------------------
    // Server thread: accept one client at a time
    // ------------------------------------------------------------------

    void RpcServer::ThreadProc()
    {
        FOCA_LOG_INFO("RPC pipe thread started.");

        HANDLE connectEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        HANDLE readEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);

        while (m_running)
        {
            HANDLE pipe = ::CreateNamedPipeW(
                m_pipeName.c_str(),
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
                ::WaitForSingleObject(m_stopEvent, 1000);
                continue;
            }

            if (WaitForClient(pipe, connectEvent))
            {
                FOCA_LOG_INFO("Client connected.");
                Session(pipe, readEvent);
                FOCA_LOG_INFO("Client session ended.");
            }

            ::DisconnectNamedPipe(pipe);
            ::CloseHandle(pipe);
        }

        ::CloseHandle(connectEvent);
        ::CloseHandle(readEvent);

        FOCA_LOG_INFO("RPC pipe thread stopped.");
    }

    bool RpcServer::WaitForClient(HANDLE pipe, HANDLE connectEvent)
    {
        OVERLAPPED ov{};
        ov.hEvent = connectEvent;
        ::ResetEvent(connectEvent);

        if (::ConnectNamedPipe(pipe, &ov))
            return true;

        switch (::GetLastError())
        {
        case ERROR_PIPE_CONNECTED:
            return true;

        case ERROR_IO_PENDING:
        {
            HANDLE handles[] = { connectEvent, m_stopEvent };
            if (::WaitForMultipleObjects(2, handles, FALSE, INFINITE) == WAIT_OBJECT_0)
                return true;

            ::CancelIoEx(pipe, &ov);
            DWORD ignored = 0;
            ::GetOverlappedResult(pipe, &ov, &ignored, TRUE);
            return false;
        }

        default:
            FOCA_LOG_WARN("ConnectNamedPipe failed: {}", static_cast<uint32_t>(::GetLastError()));
            ::WaitForSingleObject(m_stopEvent, 250);
            return false;
        }
    }

    // ------------------------------------------------------------------
    // One client session: read frames, dispatch
    // ------------------------------------------------------------------

    void RpcServer::Session(HANDLE pipe, HANDLE readEvent)
    {
        {
            std::lock_guard lock(m_writeMutex);
            m_pipe = pipe;
            m_dropClient = false;
        }
        m_connected = true;

        try
        {
            std::string pending;
            char chunk[4096];

            for (;;)
            {
                DWORD read = 0;
                if (!ReadSome(pipe, readEvent, chunk, sizeof(chunk), read))
                    break;   // client closed, error, or stopping

                pending.append(chunk, read);

                std::string body;
                while (TryExtractFrame(pending, body))
                    HandleMessage(body);

                if (m_dropClient)
                    break;
            }
        }
        catch (const std::exception& e)
        {
            FOCA_LOG_WARN("Protocol error, dropping client: {}", e.what());
        }

        m_connected = false;
        std::lock_guard lock(m_writeMutex);
        m_pipe = nullptr;
    }

    bool RpcServer::ReadSome(HANDLE pipe, HANDLE readEvent, char* buffer, DWORD capacity, DWORD& read)
    {
        OVERLAPPED ov{};
        ov.hEvent = readEvent;
        ::ResetEvent(readEvent);

        if (!::ReadFile(pipe, buffer, capacity, nullptr, &ov))
        {
            if (::GetLastError() != ERROR_IO_PENDING)
                return false;

            HANDLE handles[] = { readEvent, m_stopEvent };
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
        auto methodIt = msg.find("method");
        if (methodIt == msg.end() || !methodIt->is_string())
            return;

        const bool isRequest = msg.contains("id");   // no id => notification, no reply
        const Json id = isRequest ? msg["id"] : Json(nullptr);
        const std::string name = methodIt->get<std::string>();

        auto handler = m_methods.find(name);
        if (handler == m_methods.end())
        {
            if (isRequest) SendError(id, -32601, "Method not found: " + name);
            return;
        }

        try
        {
            Json result = handler->second(msg.value("params", Json::array()));

            if (isRequest)
                WriteFrame(Dump({ { "jsonrpc", "2.0" }, { "id", id }, { "result", result } }));
        }
        catch (const std::exception& e)
        {
            FOCA_LOG_WARN("RPC method '{}' failed: {}", name, e.what());
            if (isRequest) SendError(id, -32603, e.what());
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

        std::lock_guard lock(m_writeMutex);
        if (!m_pipe)
            return false;

        OVERLAPPED ov{};
        ov.hEvent = m_writeEvent;
        ::ResetEvent(m_writeEvent);

        DWORD written = 0;
        if (!::WriteFile(m_pipe, frame.data(), static_cast<DWORD>(frame.size()), nullptr, &ov))
        {
            if (::GetLastError() != ERROR_IO_PENDING)
            {
                m_dropClient = true;
                return false;
            }

            if (::WaitForSingleObject(m_writeEvent, kWriteTimeoutMs) != WAIT_OBJECT_0)
            {
                // GUI is not draining the pipe: cancel everything so the reader wakes up and ends the session.
                FOCA_LOG_WARN("Client too slow; dropping it.");
                m_dropClient = true;
                ::CancelIoEx(m_pipe, nullptr);
                ::GetOverlappedResult(m_pipe, &ov, &written, TRUE);
                return false;
            }
        }

        if (!::GetOverlappedResult(m_pipe, &ov, &written, FALSE) || written != frame.size())
        {
            m_dropClient = true;
            return false;
        }
        return true;
    }
}
