#pragma once
#include <Windows.h>

#include <functional>
#include <string>
#include <string_view>
#include <vector>


namespace Foca::Windowing
{
    class WindowBlacklist
    {
    public:
        using Predicate = std::function<bool(HWND)>;

        class Builder;

        /* Returns true (and the rule description) if any rule matches. */
        bool Matches(HWND hwnd, std::string* matched_rule = nullptr) const;

        static Builder Create();

        /* Desktop, taskbar, Start/Search hosts, etc. */
        static WindowBlacklist ShellDefaults();

    private:
        struct Rule
        {
            std::string description;
            Predicate   predicate;
        };

        std::vector<Rule> rules_;
    };

    class WindowBlacklist::Builder
    {
    public:
        Builder& ClassName(std::wstring name);
        Builder& ClassNames(std::initializer_list<std::wstring> names);
        Builder& ProcessName(std::wstring exe_name);          // "notepad.exe"
        Builder& TitleContains(std::wstring text);
        Builder& ClassInProcess(std::wstring class_name,      // e.g. Progman in explorer.exe
            std::wstring exe_name);
        Builder& Where(std::string description, Predicate predicate);

        WindowBlacklist Build();

    private:
        WindowBlacklist list_;
    };
}