#include "pch.h"
#include "ProcessBlacklist.h"

#include <cwctype>
#include <iterator>

namespace Foca::Windowing
{

    void ProcessBlacklist::Add(std::wstring path)
    {
        m_paths.insert(Normalize(std::move(path)));
    }

    bool ProcessBlacklist::IsBlacklisted(HWND hwnd) const
    {
        DWORD processId = 0;

        if (::GetWindowThreadProcessId(hwnd, &processId) == 0)
            return false;

        HANDLE process = ::OpenProcess(
            PROCESS_QUERY_LIMITED_INFORMATION,
            FALSE,
            processId);

        if (!process)
            return false;

        wchar_t path[MAX_PATH];
        DWORD length = static_cast<DWORD>(std::size(path));

        const BOOL success = ::QueryFullProcessImageNameW(
            process,
            0,
            path,
            &length);

        ::CloseHandle(process);

        if (!success)
            return false;

        return m_paths.contains(
            Normalize(std::wstring(path, length)));
    }

    std::wstring ProcessBlacklist::Normalize(std::wstring path)
    {
        // Windows paths are case-insensitive.
        for (wchar_t& c : path)
            c = static_cast<wchar_t>(::towlower(c));

        return path;
    }

} // namespace Foca::Windowing