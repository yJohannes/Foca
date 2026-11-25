#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include <windows.h>
#include <nlohmann/json.hpp>

namespace Foca::IPC
{
    /// Minimal JSON-RPC 2.0 server over ONE duplex named pipe (byte mode, "Content-Length: N\r\n\r\n" framing).
    /// Wire-compatible with StreamJsonRpc's HeaderDelimitedMessageHandler on the GUI side.
    ///
    ///  * Register(): expose a method. Params arrive as the JSON "params" value (we use positional arrays).
    ///    Return the JSON result; throw std::exception to send a JSON-RPC error.
    ///  * Notify(): push a notification to the GUI from ANY thread.
    ///
    /// Handlers run on the pipe thread. Do not touch state owned by another thread from them:
    /// post to that thread instead.
    class RpcServer
    {
    public:
        using Json = nlohmann::json;
        using Method = std::function<Json(const Json& params)>;

        explicit RpcServer(std::wstring pipeName);
        ~RpcServer();

        RpcServer(const RpcServer&) = delete;
        RpcServer& operator=(const RpcServer&) = delete;

        /// Call before Start().
        void Register(std::string name, Method handler);

        bool Start();
        void Stop();

        bool IsConnected() const { return m_connected; }

        /// `params` must be a JSON array (positional). Returns false if no client / write failed.
        bool Notify(const std::string& method, const Json& params);

    private:
        void ThreadProc();
        bool WaitForClient(HANDLE pipe, HANDLE connectEvent);
        void Session(HANDLE pipe, HANDLE readEvent);
        bool ReadSome(HANDLE pipe, HANDLE readEvent, char* buffer, DWORD capacity, DWORD& read);
        void HandleMessage(const std::string& body);
        void SendError(const Json& id, int code, const std::string& message);
        bool WriteFrame(const std::string& body);

        std::wstring m_pipeName;
        std::unordered_map<std::string, Method> m_methods;

        std::thread m_thread;
        std::atomic<bool> m_running{ false };
        std::atomic<bool> m_connected{ false };
        std::atomic<bool> m_dropClient{ false };

        HANDLE m_stopEvent = nullptr;    // manual-reset
        HANDLE m_writeEvent = nullptr;   // used by WriteFrame, guarded by m_writeMutex

        std::mutex m_writeMutex;         // also guards m_pipe
        HANDLE m_pipe = nullptr;         // non-null only while a client is connected
    };
}
