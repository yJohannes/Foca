#include "pch.h"
#include "Log.h"

namespace Foca::Core
{
    void Log::Initialize(const std::filesystem::path& logFolderPath)
    {
        std::vector<spdlog::sink_ptr> sinks;

        sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
        //sinks.push_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>(logFolderPath.string(), true));
        sinks.push_back(
            std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                logFolderPath.string(),
                10 * 1024 * 1024, // 10 MB
                5,                // keep 5 rotated files
                false             // DON'T rotate on startup
            )
        );
        sinks.push_back(std::make_shared<spdlog::sinks::msvc_sink_mt>());

        // CORE LOGGER (engine/internal)
        s_Logger = std::make_shared<spdlog::logger>(
            "OL", sinks.begin(), sinks.end());
        s_Logger->set_level(spdlog::level::trace);
        s_Logger->flush_on(spdlog::level::debug);

        FOCA_LOG_INFO("Logger created and configured (level=trace, flush_on=debug)");

        spdlog::register_logger(s_Logger);

        FOCA_LOG_INFO("Registered logger.");

        spdlog::set_default_logger(s_Logger);
    }

    void Log::Shutdown()
    {
        FOCA_LOG_INFO("Shutting down logging subsystem (spdlog::shutdown)");
        spdlog::shutdown();
	}

    std::string Log::HrToString(HRESULT hr)
    {
        char* msg = nullptr;

        DWORD size = ::FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER |
            FORMAT_MESSAGE_FROM_SYSTEM |    
            FORMAT_MESSAGE_IGNORE_INSERTS,
            nullptr,
            hr,
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            (LPSTR)&msg,
            0,
            nullptr
        );

        std::string result;

        if (size && msg)
        {
            result = msg;
            ::LocalFree(msg);

            FOCA_LOG_DEBUG("Translated HRESULT {:#010x} to message: {}", static_cast<uint32_t>(hr), result);

        }
        else
        {
            result = "Unknown HRESULT";

            FOCA_LOG_WARN("Failed to translate HRESULT {:#010x}, returning placeholder message", static_cast<uint32_t>(hr));
        }

        return result;
    }

    std::shared_ptr<spdlog::logger> Log::s_Logger;
}