#include "pch.h"
#include "Log.h"

#include <vector>

namespace Foca::Core
{
    namespace
    {
        // The debug and trace messages contain window titles, which can be private.
        // So don't turn them on in Release builds.
#ifdef _DEBUG
        constexpr auto log_level = spdlog::level::trace;
#else
        constexpr auto log_level = spdlog::level::info;
#endif
    }

    std::shared_ptr<spdlog::logger>& Log::GetCoreLogger()
    {
        // Leaked on purpose: never destroyed, so it outlives every other static.
        static auto* logger_holder = new std::shared_ptr<spdlog::logger>();
        return *logger_holder;
    }

    void Log::Initialize(const std::filesystem::path& log_file_path)
    {
        if (GetCoreLogger())
        {
            return; // already initialized
        }

        std::vector<spdlog::sink_ptr> sinks;

        sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
        sinks.push_back(
            std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                log_file_path.wstring(), // needs SPDLOG_WCHAR_FILENAMES
                10 * 1024 * 1024, // 10 MB
                1,                // rotated files to keep
                false             // don't rotate on startup
            )
        );
        sinks.push_back(std::make_shared<spdlog::sinks::msvc_sink_mt>());

        auto logger = std::make_shared<spdlog::logger>("OL", sinks.begin(), sinks.end());
        logger->set_level(log_level);
        logger->flush_on(spdlog::level::debug);

        // Registers by name and makes it the default logger.
        spdlog::set_default_logger(logger);

        GetCoreLogger() = std::move(logger);

        FOCA_LOG_INFO("Logger created and configured (level={})", spdlog::level::to_string_view(log_level));
    }

    void Log::Shutdown()
    {
        auto& logger = GetCoreLogger();
        if (!logger)
        {
            return;
        }

        FOCA_LOG_INFO("Shutting down logging subsystem");
        logger->flush();

        // Unregister from spdlog only. Don't call spdlog::shutdown() and don't
        // reset the logger: destructors that run later can still log safely.
        spdlog::drop_all();
    }

    std::string Log::HrToString(HRESULT hr)
    {
        char* msg = nullptr;

        const DWORD size = ::FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER |
            FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
            nullptr,
            static_cast<DWORD>(hr),
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&msg),
            0,
            nullptr
        );

        std::string result;

        if (size && msg)
        {
            result.assign(msg, size);
            ::LocalFree(msg);

            // FormatMessage appends "\r\n"
            while (!result.empty() && (result.back() == '\r' || result.back() == '\n' || result.back() == ' '))
            {
                result.pop_back();
            }
        }
        else
        {
            result = "Unknown HRESULT";
            FOCA_LOG_WARN("Failed to translate HRESULT {:#010x}, returning placeholder message",
                          static_cast<uint32_t>(hr));
        }

        return result;
    }
}
