#pragma once

#include <windows.h>

#include <string>
#include <unordered_set>

namespace Foca::Windowing
{

    class ProcessBlacklist
    {
    public:
        void Add(std::wstring path);

        [[nodiscard]]
        bool IsBlacklisted(HWND hwnd) const;

    private:
        std::unordered_set<std::wstring> m_paths;

        static std::wstring Normalize(std::wstring path);
    };

} // namespace Foca::Windowing