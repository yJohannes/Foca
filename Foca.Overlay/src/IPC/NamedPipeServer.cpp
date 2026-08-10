#include "pch.h"
#include "NamedPipeServer.h"

#include <vector>

#include "Core/Log.h"

namespace Foca::IPC
{
    NamedPipeServer::NamedPipeServer(std::wstring pipeName, MessageHandler handler)
        : m_pipeName(std::wstring(LR"(\\.\pipe\)") + std::move(pipeName))
        , m_handler(std::move(handler))
    {}

    NamedPipeServer::~NamedPipeServer()
    {
        Stop();
    }

    bool NamedPipeServer::Start()
    {
        if (m_running)
            return true;

        m_running = true;
        m_thread = std::thread(&NamedPipeServer::ThreadProc, this);
        return true;
    }

    void NamedPipeServer::Stop()
    {
        if (!m_running)
            return;

        m_running = false;

        if (m_pipeHandle != INVALID_HANDLE_VALUE)
        {
            ::CancelIoEx(m_pipeHandle, nullptr);
            ::CloseHandle(m_pipeHandle);
            m_pipeHandle = INVALID_HANDLE_VALUE;
        }

        if (m_thread.joinable())
            m_thread.join();
    }


    void NamedPipeServer::ThreadProc()
    {
        FOCA_LOG_INFO("Named pipe server thread started ({})", std::string(m_pipeName.begin(), m_pipeName.end()));

        while (m_running)
        {
            FOCA_LOG_DEBUG("Creating named pipe instance...");

            m_pipeHandle = ::CreateNamedPipeW(
                m_pipeName.c_str(),
                PIPE_ACCESS_DUPLEX,
                PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
                1,      // single client instance: one control panel per overlay
                4096,   // out buffer size
                4096,   // in buffer size
                0,      // default timeout
                nullptr
            );

            if (m_pipeHandle == INVALID_HANDLE_VALUE)
            {
                FOCA_LOG_CRITICAL(
                    "CreateNamedPipe failed: {}",
                    Foca::Core::Log::HrToString(::HRESULT_FROM_WIN32(::GetLastError())));
                break;
            }

            FOCA_LOG_DEBUG("Waiting for client connection...");

            BOOL connected = ::ConnectNamedPipe(m_pipeHandle, nullptr)
                ? TRUE
                : (::GetLastError() == ERROR_PIPE_CONNECTED);

            if (!m_running)
            {
                FOCA_LOG_DEBUG("Named pipe server stopping.");
                break;
            }

            if (connected)
            {
                FOCA_LOG_INFO("Client connected.");

                std::vector<char> buffer(4096);

                for (;;)
                {
                    DWORD bytesRead = 0;
                    BOOL ok = ::ReadFile(
                        m_pipeHandle,
                        buffer.data(),
                        static_cast<DWORD>(buffer.size()),
                        &bytesRead,
                        nullptr);

                    if (!ok)
                    {
                        auto hr = ::GetLastError();
                        FOCA_LOG_INFO(
                            "Client disconnected or ReadFile failed HRESULT {:#010x}: {}",
                            static_cast<uint32_t>(hr),
                            Foca::Core::Log::HrToString(::HRESULT_FROM_WIN32(hr)));

                        break;
                    }

                    if (bytesRead == 0)
                    {
                        FOCA_LOG_INFO("Client closed the pipe.");
                        break;
                    }

                    std::string message(buffer.data(), bytesRead);

                    FOCA_LOG_TRACE(
                        "Received {} bytes: '{}'",
                        bytesRead,
                        message);

                    std::string reply = m_handler ? m_handler(message) : std::string();

                    FOCA_LOG_TRACE(
                        "Sending {} bytes: '{}'",
                        reply.size(),
                        reply);

                    DWORD bytesWritten = 0;
                    if (!::WriteFile(
                        m_pipeHandle,
                        reply.data(),
                        static_cast<DWORD>(reply.size()),
                        &bytesWritten,
                        nullptr))
                    {
                        auto hr = ::GetLastError();
                        FOCA_LOG_WARN(
                            "WriteFile failed HRESULT {:#010x}: {}",
                            static_cast<uint32_t>(hr),
                            Foca::Core::Log::HrToString(::HRESULT_FROM_WIN32(hr)));
                        break;
                    }

                    FOCA_LOG_TRACE("Sent {} bytes.", bytesWritten);
                }

                FOCA_LOG_INFO("Client session ended.");
            }
            else
            {
                auto hr = ::GetLastError();
                FOCA_LOG_WARN(
                    "ConnectNamedPipe failed HRESULT {:#010x}: {}",
                    static_cast<uint32_t>(hr),
                    Foca::Core::Log::HrToString(::HRESULT_FROM_WIN32(hr)));
            }

            ::DisconnectNamedPipe(m_pipeHandle);
            ::CloseHandle(m_pipeHandle);
            m_pipeHandle = INVALID_HANDLE_VALUE;
        }

        FOCA_LOG_INFO("Named pipe server thread stopped.");
    }
}
