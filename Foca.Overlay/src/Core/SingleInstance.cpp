#include "pch.h"
#include "SingleInstance.h"


namespace Foca::Core
{
    SingleInstance::SingleInstance(SingleInstanceType type, const std::wstring& mutex_name)
    {
        std::wstring full_mutex_name = (type == SingleInstanceType::Global ? L"Global\\" : L"Local\\") + mutex_name;

        mutex_ = ::CreateMutexW(
            nullptr,
            TRUE,
            full_mutex_name.c_str());

        already_running_ =
            (::GetLastError() == ERROR_ALREADY_EXISTS);
    }

    SingleInstance::~SingleInstance()
    {
        if (mutex_)
        {
            ::ReleaseMutex(mutex_);
            ::CloseHandle(mutex_);
        }
    }

    bool SingleInstance::AlreadyRunning() const
    {
        return already_running_;
    }
}