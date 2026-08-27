#pragma once

#include <source_location>
#include <string_view>

namespace Foca
{
    [[noreturn]]
    void AssertFailure(
        std::string_view expression,
        std::string_view message,
        const std::source_location& location =
        std::source_location::current());
}

#define FOCA_ASSERT(condition, message)                              \
    do                                                               \
    {                                                                \
        const bool focaAssertResult = static_cast<bool>(condition);  \
                                                                     \
        if (!focaAssertResult)                                       \
        {                                                            \
            ::Foca::AssertFailure(                                   \
                #condition,                                          \
                (message),                                            \
                std::source_location::current());                    \
        }                                                            \
    } while (false)