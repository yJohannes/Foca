#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/msvc_sink.h>


namespace Foca::Core
{
    class Log
    {
    public:
        static void Initialize(const std::filesystem::path& log_file_path);

        // Flushes and unregisters from spdlog. The logger object itself stays
        // alive, so late destructors can still log safely.
        static void Shutdown();

        static std::string HrToString(HRESULT hr);

        // Holder is intentionally leaked (never destroyed), which avoids
        // static-destruction-order crashes when other statics log on exit.
        static std::shared_ptr<spdlog::logger>& GetCoreLogger();

        // Raw pointer, or nullptr if Initialize() has not run yet.
        static spdlog::logger* Logger() { return GetCoreLogger().get(); }
    };
}

// Null-safe: logging before Initialize() is a no-op instead of a crash.
#define FOCA_LOG_IMPL(level, ...)                                          \
    do                                                                     \
    {                                                                      \
        if (auto* foca_logger_ = ::Foca::Core::Log::Logger())              \
        {                                                                  \
            foca_logger_->level(__VA_ARGS__);                              \
        }                                                                  \
    } while (0)

#define FOCA_LOG_TRACE(...)    FOCA_LOG_IMPL(trace, __VA_ARGS__)
#define FOCA_LOG_DEBUG(...)    FOCA_LOG_IMPL(debug, __VA_ARGS__)
#define FOCA_LOG_INFO(...)     FOCA_LOG_IMPL(info, __VA_ARGS__)
#define FOCA_LOG_WARN(...)     FOCA_LOG_IMPL(warn, __VA_ARGS__)
#define FOCA_LOG_ERROR(...)    FOCA_LOG_IMPL(error, __VA_ARGS__)
#define FOCA_LOG_CRITICAL(...) FOCA_LOG_IMPL(critical, __VA_ARGS__)

/*
LOG LEVELS

TRACE    - Extremely detailed diagnostics (internal flow, per-frame updates). Usually off in production.
INFO     - Normal application events (startup complete, subsystem initialized).
WARN     - Unexpected but safe to continue (missing optional resource, fallback used).
ERROR    - A failure that affects functionality (failed to load texture, invalid state).
CRITICAL - Severe unrecoverable failure (renderer init failed, fatal exception).
*/
