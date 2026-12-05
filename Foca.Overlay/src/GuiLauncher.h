#pragma once

#include <Windows.h>

#include <filesystem>


namespace Foca
{
    namespace fs = std::filesystem;

    bool LaunchGui()
    {
        wchar_t buf[MAX_PATH];
        ::GetModuleFileNameW(nullptr, buf, MAX_PATH);
        fs::path overlay_dir = fs::path(buf).parent_path();

        // Packaged: ...\AppX\Foca.Overlay\ -> ...\AppX\Foca.Gui\Foca.Gui.exe
        fs::path gui = overlay_dir.parent_path() / L"Foca.Gui" / L"Foca.Gui.exe";

        if (!fs::exists(gui))
            return false; // dev fallback goes here, see below

        STARTUPINFOW si{ sizeof(si) };
        PROCESS_INFORMATION pi{};
        std::wstring cmd = L"\"" + gui.wstring() + L"\"";
        std::wstring dir = gui.parent_path().wstring();

        if (!::CreateProcessW(gui.c_str(), cmd.data(), nullptr, nullptr, FALSE,
            0, nullptr, dir.c_str(), &si, &pi))
            return false;

        ::CloseHandle(pi.hThread);
        ::CloseHandle(pi.hProcess);
        return true;
    }
}