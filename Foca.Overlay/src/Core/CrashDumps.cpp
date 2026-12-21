#include "pch.h"
#include "CrashDumps.h"

#include <DbgHelp.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <system_error>
#include <vector>

#include "Log.h"
#include "Strings.h"


namespace Foca::Core::CrashDumps
{
    namespace
    {
        // The dump is written on its own thread, started before anything goes wrong. The thread
        // that crashed may have no stack left (a stack overflow), and a dump of a thread made by
        // itself shows the dump code instead of the crash.
        std::wstring folder_;
        HANDLE requested_ = nullptr;
        HANDLE written_ = nullptr;
        EXCEPTION_POINTERS* exception_ = nullptr;
        DWORD thread_id_ = 0;
        LONG crashed_ = 0;

        // Long enough for a minidump, short enough that a hung writer doesn't keep a crashed
        // program on the screen.
        constexpr DWORD wait_for_dump_ms = 10'000;

        DWORD WINAPI WriterThread(void*)
        {
            ::WaitForSingleObject(requested_, INFINITE);

            SYSTEMTIME time;
            ::GetLocalTime(&time);

            wchar_t name[64];
            std::swprintf(name, std::size(name), L"Foca.Overlay %04u-%02u-%02u %02u-%02u-%02u.dmp",
                time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);

            const std::filesystem::path file = std::filesystem::path(folder_) / name;

            if (Write(file, exception_, thread_id_))
                FOCA_LOG_CRITICAL("Foca.Overlay crashed. Saved a crash dump to {}", Strings::WideToUtf8(file.wstring()));
            else
                FOCA_LOG_CRITICAL("Foca.Overlay crashed. Couldn't save a crash dump.");

            ::SetEvent(written_);
            return 0;
        }

        /// Only the first crash is saved: a second one is usually caused by the first.
        void WriteOnce(EXCEPTION_POINTERS* exception)
        {
            if (::InterlockedExchange(&crashed_, 1) != 0 || !requested_)
                return;

            exception_ = exception;
            thread_id_ = ::GetCurrentThreadId();
            ::SetEvent(requested_);
            ::WaitForSingleObject(written_, wait_for_dump_ms);
        }

        LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS* exception)
        {
            WriteOnce(exception);
            return EXCEPTION_CONTINUE_SEARCH; // Windows then ends the program as it would have
        }

        // These end the program without an exception for the handler above, so they get one.
        [[noreturn]] void CrashWithDump()
        {
            __try
            {
                ::RaiseException(STATUS_FATAL_APP_EXIT, EXCEPTION_NONCONTINUABLE, 0, nullptr);
            }
            __except (WriteOnce(GetExceptionInformation()), EXCEPTION_EXECUTE_HANDLER)
            {
            }

            std::abort();
        }

        void OnTerminate()
        {
            FOCA_LOG_CRITICAL("A C++ exception wasn't caught.");
            CrashWithDump();
        }

        void OnPureCall()
        {
            CrashWithDump();
        }

        void OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t)
        {
            CrashWithDump();
        }
    }

    void Install(const std::filesystem::path& folder)
    {
        std::error_code error;
        std::filesystem::create_directories(folder, error);

        if (error)
        {
            FOCA_LOG_WARN("Crash dumps are off: couldn't create their folder ({})", error.message());
            return;
        }

        RemoveOldest(folder, max_dumps - 1); // room for the next one

        folder_ = folder.wstring();
        requested_ = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        written_ = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);

        if (!requested_ || !written_ || !::CreateThread(nullptr, 0, WriterThread, nullptr, 0, nullptr))
        {
            FOCA_LOG_WARN("Crash dumps are off: couldn't start their thread ({})", ::GetLastError());
            requested_ = nullptr;
            return;
        }

        ::SetUnhandledExceptionFilter(OnUnhandledException);
        std::set_terminate(OnTerminate);
        ::_set_purecall_handler(OnPureCall);
        ::_set_invalid_parameter_handler(OnInvalidParameter);
    }

    bool Write(const std::filesystem::path& file, EXCEPTION_POINTERS* exception, DWORD thread_id)
    {
        const HANDLE handle = ::CreateFileW(
            file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

        if (handle == INVALID_HANDLE_VALUE)
            return false;

        MINIDUMP_EXCEPTION_INFORMATION info{ thread_id, exception, FALSE };

        // Small, and without the rest of the memory, which could hold window titles.
        const auto type = static_cast<MINIDUMP_TYPE>(
            MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules | MiniDumpWithProcessThreadData);

        const BOOL written = ::MiniDumpWriteDump(
            ::GetCurrentProcess(), ::GetCurrentProcessId(), handle, type,
            exception ? &info : nullptr, nullptr, nullptr);

        ::CloseHandle(handle);

        if (!written)
            ::DeleteFileW(file.c_str());

        return written;
    }

    void RemoveOldest(const std::filesystem::path& folder, std::size_t keep)
    {
        std::error_code error;
        std::vector<std::filesystem::directory_entry> dumps;

        for (const auto& entry : std::filesystem::directory_iterator(folder, error))
        {
            if (entry.is_regular_file(error) && entry.path().extension() == L".dmp")
                dumps.push_back(entry);
        }

        if (dumps.size() <= keep)
            return;

        std::ranges::sort(dumps, [](const auto& a, const auto& b)
        {
            std::error_code ignored;
            return a.last_write_time(ignored) > b.last_write_time(ignored);
        });

        for (auto it = dumps.begin() + keep; it != dumps.end(); ++it)
            std::filesystem::remove(it->path(), error);
    }
}
