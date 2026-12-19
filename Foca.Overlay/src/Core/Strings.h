#pragma once

#include <Windows.h>

#include <string>
#include <string_view>


namespace Foca::Core::Strings
{
    inline std::string WideToUtf8(std::wstring_view input)
    {
        if (input.empty())
            return {};

        const int size = ::WideCharToMultiByte(
            CP_UTF8,
            0,
            input.data(),
            static_cast<int>(input.size()),
            nullptr,
            0,
            nullptr,
            nullptr);

        if (size <= 0)
            return {};

        std::string result(size, '\0');

        ::WideCharToMultiByte(
            CP_UTF8,
            0,
            input.data(),
            static_cast<int>(input.size()),
            result.data(),
            size,
            nullptr,
            nullptr);

        return result;
    }
}

