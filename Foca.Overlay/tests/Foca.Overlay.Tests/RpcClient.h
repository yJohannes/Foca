#pragma once

#include <stdexcept>
#include <string>

#include <Windows.h>

#include <nlohmann/json.hpp>


namespace Foca::Tests
{
    using Json = nlohmann::json;

    inline std::string Frame(const std::string& body)
    {
        return "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
    }

    /// The GUI's side of the pipe.
    class Client
    {
    public:
        explicit Client(const std::wstring& name)
        {
            const std::wstring path = LR"(\\.\pipe\)" + name;

            // The server thread may not have created the pipe yet.
            for (int attempt = 0; attempt < 500 && pipe_ == INVALID_HANDLE_VALUE; ++attempt)
            {
                pipe_ = ::CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);

                if (pipe_ == INVALID_HANDLE_VALUE)
                    ::Sleep(10);
            }

            if (pipe_ == INVALID_HANDLE_VALUE)
                throw std::runtime_error("Couldn't connect to the pipe.");
        }

        ~Client() { ::CloseHandle(pipe_); }

        Client(const Client&) = delete;
        Client& operator=(const Client&) = delete;

        void Send(const std::string& bytes)
        {
            DWORD written = 0;
            if (!::WriteFile(pipe_, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr))
                throw std::runtime_error("Write failed.");
        }

        Json Receive()
        {
            std::string header;
            while (!header.ends_with("\r\n\r\n"))
                header += Read(1);

            return Json::parse(Read(std::stoul(header.substr(header.find(':') + 1))));
        }

        Json Call(const std::string& method, const Json& params = Json::array())
        {
            Send(Frame(Json{ { "jsonrpc", "2.0" }, { "id", 1 }, { "method", method }, { "params", params } }.dump()));

            // Notifications have no id. They can arrive at any time, for example when a window opens.
            for (;;)
            {
                Json message = Receive();

                if (message.contains("id"))
                    return message;
            }
        }

    private:
        std::string Read(size_t count)
        {
            std::string bytes(count, '\0');

            for (size_t done = 0; done < count;)
            {
                DWORD read = 0;
                if (!::ReadFile(pipe_, bytes.data() + done, static_cast<DWORD>(count - done), &read, nullptr) || read == 0)
                    throw std::runtime_error("The server closed the pipe.");
                done += read;
            }

            return bytes;
        }

        HANDLE pipe_ = INVALID_HANDLE_VALUE;
    };
}
