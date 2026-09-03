#include "pch.h"
#include "Core/Assert.h"

#include "Core/Log.h"

#include <cstdlib>


namespace Foca
{

    [[noreturn]]
    void AssertFailure(
        std::string_view expression,
        std::string_view message,
        const std::source_location& location)
    {
        FOCA_LOG_CRITICAL(
            "Assertion failed: {} | expression='{}' | file='{}' | line={} | function='{}'",
            message,
            expression,
            location.file_name(),
            location.line(),
            location.function_name()
        );

#ifdef _WIN32
        /*
         * Break into an attached debugger.
         *
         * IsDebuggerPresent() prevents DebugBreak from being triggered
         * when running normally without a debugger.
         */
        if (::IsDebuggerPresent())
            ::DebugBreak();
#endif

        std::abort();
    }

}