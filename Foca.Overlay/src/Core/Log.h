#pragma once

#include <filesystem>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/msvc_sink.h>


namespace Foca::Core
{
    class Log
    {
    public:
        static void Initialize(const std::filesystem::path& logFolderPath);
        static void Shutdown();
		static std::string HrToString(HRESULT hr);

        static std::shared_ptr<spdlog::logger>& GetCoreLogger() { return s_Logger; }

    private:
        static std::shared_ptr<spdlog::logger> s_Logger;
    };
}

/*
LOG LEVELS

TRACE
- Extremely detailed diagnostic information
- Used for debugging internal flow, variables, function calls, frame updates
- Usually disabled in production builds

INFO
- General application events and normal operation
- Example: startup complete, subsystem initialized, file loaded

WARN
- Something unexpected happened, but the application can continue safely
- Example: missing optional resource, fallback used, retry triggered

ERROR
- A failure occurred that affects functionality
- Example: failed to load texture, network request failed, invalid state

CRITICAL
- Severe unrecoverable failure
- Application or subsystem may shut down or become unstable
- Example: renderer initialization failed, fatal exception, memory corruption
*/
#define FOCA_LOG_TRACE(...)    ::Foca::Core::Log::GetCoreLogger()->trace(__VA_ARGS__)
#define FOCA_LOG_DEBUG(...)     ::Foca::Core::Log::GetCoreLogger()->debug(__VA_ARGS__)
#define FOCA_LOG_INFO(...)     ::Foca::Core::Log::GetCoreLogger()->info(__VA_ARGS__)
#define FOCA_LOG_WARN(...)     ::Foca::Core::Log::GetCoreLogger()->warn(__VA_ARGS__)
#define FOCA_LOG_ERROR(...)    ::Foca::Core::Log::GetCoreLogger()->error(__VA_ARGS__)
#define FOCA_LOG_CRITICAL(...) ::Foca::Core::Log::GetCoreLogger()->critical(__VA_ARGS__)
