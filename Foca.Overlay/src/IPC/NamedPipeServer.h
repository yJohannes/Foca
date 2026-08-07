#pragma once

#include <string>
#include <thread>
#include <atomic>
#include <functional>

#include <windows.h>


namespace Foca::IPC
{
    class NamedPipeServer
    {
    public:
        using MessageHandler = std::function<std::string(const std::string& message)>;

        NamedPipeServer(std::wstring pipeName, MessageHandler handler);
        ~NamedPipeServer();

        NamedPipeServer(const NamedPipeServer&) = delete;
        NamedPipeServer& operator=(const NamedPipeServer&) = delete;

        bool Start();
        void Stop();

    private:
        void ThreadProc();

        std::wstring      m_pipeName;
        MessageHandler    m_handler;
        std::thread       m_thread;
        std::atomic<bool> m_running{ false };
        HANDLE            m_pipeHandle = INVALID_HANDLE_VALUE;
    };
}