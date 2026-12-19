#include "pch.h"
#include "WindowBlacklist.h"

#include "Core/Strings.h"


namespace Foca::Windowing
{
    namespace
    {
        std::wstring GetClass(HWND hwnd)
        {
            wchar_t buf[256]{};
            ::GetClassNameW(hwnd, buf, static_cast<int>(std::size(buf)));
            return buf;
        }

        std::wstring GetTitle(HWND hwnd)
        {
            wchar_t buf[512]{};
            ::GetWindowTextW(hwnd, buf, static_cast<int>(std::size(buf)));
            return buf;
        }

        std::wstring GetProcessName(HWND hwnd)
        {
            DWORD pid = 0;
            ::GetWindowThreadProcessId(hwnd, &pid);
            if (!pid)
                return {};

            HANDLE proc = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (!proc)
                return {};

            wchar_t path[MAX_PATH]{};
            DWORD len = static_cast<DWORD>(std::size(path));
            std::wstring result;

            if (::QueryFullProcessImageNameW(proc, 0, path, &len))
            {
                result.assign(path, len);
                if (auto pos = result.find_last_of(L"\\/"); pos != std::wstring::npos)
                    result.erase(0, pos + 1);
            }

            ::CloseHandle(proc);
            return result;
        }

        bool EqualsI(const std::wstring& a, const std::wstring& b)
        {
            return _wcsicmp(a.c_str(), b.c_str()) == 0;
        }
    }

    bool WindowBlacklist::Matches(HWND hwnd, std::string* matched_rule) const
    {
        for (const auto& rule : rules_)
        {
            if (rule.predicate(hwnd))
            {
                if (matched_rule)
                    *matched_rule = rule.description;
                return true;
            }
        }
        return false;
    }

    WindowBlacklist::Builder WindowBlacklist::Create() { return {}; }

    WindowBlacklist WindowBlacklist::ShellDefaults()
    {
        return Create()
            .ClassNames({
                L"Progman",                                  // desktop
                L"WorkerW",                                  // desktop wallpaper host
                L"Shell_TrayWnd",                            // taskbar
                L"Shell_SecondaryTrayWnd",                   // taskbar on other monitors
                L"NotifyIconOverflowWindow",                 // tray overflow
                L"TopLevelWindowForOverflowXamlIsland",      // Win11 tray overflow
                L"XamlExplorerHostIslandWindow",             // Win11 shell XAML islands
                L"Windows.UI.Core.CoreWindow",               // Start, Search, Action Center
                L"MultitaskingViewFrame",                    // Alt+Tab / Task View
                L"ForegroundStaging",
                L"Xaml_WindowedPopupClass",
                })
                .Build();
    }

    using Builder = WindowBlacklist::Builder;

    Builder& Builder::ClassName(std::wstring name)
    {
        auto desc = "class == " + Core::Strings::WideToUtf8(name);
        return Where(std::move(desc), [n = std::move(name)](HWND h) { return EqualsI(GetClass(h), n); });
    }

    Builder& Builder::ClassNames(std::initializer_list<std::wstring> names)
    {
        for (const auto& n : names)
            ClassName(n);
        return *this;
    }

    Builder& Builder::ProcessName(std::wstring exe)
    {
        auto desc = "process == " + Core::Strings::WideToUtf8(exe);
        return Where(std::move(desc), [e = std::move(exe)](HWND h) { return EqualsI(GetProcessName(h), e); });
    }

    Builder& Builder::TitleContains(std::wstring text)
    {
        auto desc = "title contains " + Core::Strings::WideToUtf8(text);
        return Where(std::move(desc), [t = std::move(text)](HWND h)
            {
                return GetTitle(h).find(t) != std::wstring::npos;
            });
    }

    Builder& Builder::ClassInProcess(std::wstring cls, std::wstring exe)
    {
        auto desc = "class == " + Core::Strings::WideToUtf8(cls) + " in " + Core::Strings::WideToUtf8(exe);
        return Where(std::move(desc), [c = std::move(cls), e = std::move(exe)](HWND h)
            {
                return EqualsI(GetClass(h), c) && EqualsI(GetProcessName(h), e);
            });
    }

    Builder& Builder::Where(std::string description, Predicate predicate)
    {
        list_.rules_.push_back({ std::move(description), std::move(predicate) });
        return *this;
    }

    WindowBlacklist Builder::Build() { return std::move(list_); }
}