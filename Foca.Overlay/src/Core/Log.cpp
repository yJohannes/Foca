#include "Log.h"

namespace Foca::Core
{
    void Log::Initialize(const std::filesystem::path& logFolderPath)
    {
        std::vector<spdlog::sink_ptr> sinks;

        sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
        sinks.push_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>(logFolderPath.string(), true));
        sinks.push_back(std::make_shared<spdlog::sinks::msvc_sink_mt>());

        // CORE LOGGER (engine/internal)
        s_CoreLogger = std::make_shared<spdlog::logger>(
            "CORE", sinks.begin(), sinks.end());
        s_CoreLogger->set_level(spdlog::level::trace);
        s_CoreLogger->flush_on(spdlog::level::debug);

        // Log that core logger was created
        FOCA_CORE_INFO("Core logger created and configured (level=trace, flush_on=debug)");

        // CLIENT LOGGER (user-facing)
        s_ClientLogger = std::make_shared<spdlog::logger>(
            "CLIENT", sinks.begin(), sinks.end());
        s_ClientLogger->set_level(spdlog::level::trace);
        s_ClientLogger->flush_on(spdlog::level::debug);

        FOCA_CORE_INFO("Client logger created and configured (level=trace, flush_on=debug)");

        spdlog::register_logger(s_CoreLogger);
        spdlog::register_logger(s_ClientLogger);

        FOCA_CORE_INFO("Registered core and client loggers and set core as default logger");

        spdlog::set_default_logger(s_CoreLogger);
    }

    void Log::Shutdown()
    {
        FOCA_CORE_INFO("Shutting down logging subsystem (spdlog::shutdown)");
        spdlog::shutdown();
	}

    std::string Log::HrToString(HRESULT hr)
    {
        char* msg = nullptr;

        DWORD size = FormatMessageA(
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
            LocalFree(msg);

            FOCA_CORE_DEBUG("Translated HRESULT {:#010x} to message: {}", static_cast<uint32_t>(hr), result);

        }
        else
        {
            result = "Unknown HRESULT";

            FOCA_CORE_WARN("Failed to translate HRESULT {:#010x}, returning placeholder message", static_cast<uint32_t>(hr));
        }

        return result;
    }

    std::shared_ptr<spdlog::logger> Log::s_CoreLogger;
    std::shared_ptr<spdlog::logger> Log::s_ClientLogger;
}