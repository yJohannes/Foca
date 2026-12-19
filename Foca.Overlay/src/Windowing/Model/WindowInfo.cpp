#include "pch.h"
#include "Windowing/Model/WindowInfo.h"

#include "Core/Log.h"

#pragma comment(lib, "user32.lib")


namespace Foca::Windowing
{
    WindowInfo QueryWindowInfo(HWND hwnd)
    {
        WindowInfo window_info{};

        window_info.hwnd = hwnd;
        window_info.minimized = ::IsIconic(hwnd) != FALSE;

        /*
         * Process ID
         */
        ::GetWindowThreadProcessId(
            hwnd,
            &window_info.process_id
        );

        /*
         * Window title
         */
        const int title_length =
            ::GetWindowTextLengthW(hwnd);

        if (title_length > 0)
        {
            /*
             * Allocate space for the terminating null character too.
             */
            window_info.title.resize(
                static_cast<size_t>(title_length) + 1
            );

            const int actual_length =
                ::GetWindowTextW(
                    hwnd,
                    window_info.title.data(),
                    title_length + 1
                );

            window_info.title.resize(
                static_cast<size_t>(actual_length)
            );
        }

        /*
         * Window class name
         */
        {
            wchar_t class_name[256]{};

            const int length =
                ::GetClassNameW(
                    hwnd,
                    class_name,
                    static_cast<int>(std::size(class_name))
                );

            if (length > 0)
            {
                window_info.class_name.assign(
                    class_name,
                    static_cast<size_t>(length)
                );
            }
        }

        /*
         * Executable path
         */
        if (window_info.process_id != 0)
        {
            HANDLE process = ::OpenProcess(
                PROCESS_QUERY_LIMITED_INFORMATION,
                FALSE,
                window_info.process_id
            );

            if (process)
            {
                DWORD buffer_size = 32768;

                std::wstring path;
                path.resize(buffer_size);

                if (::QueryFullProcessImageNameW(
                    process,
                    0,
                    path.data(),
                    &buffer_size))
                {
                    path.resize(buffer_size);
                    window_info.executable_path = std::move(path);
                }

                ::CloseHandle(process);
            }
        }

        return window_info;
    }

    void LogWindowInfo(const WindowInfo& window_info)
    {
        FOCA_LOG_DEBUG(
            "WindowInfo: hWnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
            static_cast<void*>(window_info.hwnd),
            std::string(window_info.title.begin(), window_info.title.end()),
            window_info.process_id,
            std::string(window_info.class_name.begin(), window_info.class_name.end()),
            std::string(window_info.executable_path.begin(), window_info.executable_path.end())
        );
    }
}
