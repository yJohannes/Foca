#include "pch.h"
#include "SingleInstance.h"


namespace Foca::Core
{
    SingleInstance::SingleInstance(SingleInstanceType type, const std::wstring& mutexName)
    {
        std::wstring fullMutexName = (type == SingleInstanceType::Global ? L"Global\\" : L"Local\\") + mutexName;

        m_mutex = ::CreateMutexW(
            nullptr,
            TRUE,
            fullMutexName.c_str());

        m_alreadyRunning =
            (::GetLastError() == ERROR_ALREADY_EXISTS);
    }

    SingleInstance::~SingleInstance()
    {
        if (m_mutex)
        {
            ::ReleaseMutex(m_mutex);
            ::CloseHandle(m_mutex);
        }
    }

    bool SingleInstance::AlreadyRunning() const
    {
        return m_alreadyRunning;
    }
}