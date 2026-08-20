#pragma once

#include <spdlog/spdlog.h>

namespace Foca::Windowing::Core
{
    class Log
    {
    public:
        static void SetLogger(std::shared_ptr<spdlog::logger> logger)
        {
            s_logger = std::move(logger);
        }

        static std::shared_ptr<spdlog::logger>& Logger()
        {
            return s_logger;
        }

    private:
        inline static std::shared_ptr<spdlog::logger> s_logger;
    };
}

//#define FOCA_LOG_TRACE(...) ::Foca::Windowing::Core::Log::Logger()->trace(__VA_ARGS__)
//#define FOCA_LOG_DEBUG(...) ::Foca::Windowing::Core::Log::Logger()->debug(__VA_ARGS__)
//#define FOCA_LOG_INFO(...) ::Foca::Windowing::Core::Log::Logger()->info(__VA_ARGS__)
//#define FOCA_LOG_WARNING(...) ::Foca::Windowing::Core::Log::Logger()->warn(__VA_ARGS__)
//#define FOCA_LOG_ERROR(...) ::Foca::Windowing::Core::Log::Logger()->error(__VA_ARGS__)
//#define FOCA_LOG_CRITICAL(...) ::Foca::Windowing::Core::Log::Logger()->critical(__VA_ARGS__)
