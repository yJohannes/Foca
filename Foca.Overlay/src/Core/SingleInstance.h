#pragma once

#include <Windows.h>
#include <string>

namespace Foca::Core
{
	enum class SingleInstanceType
	{
		Local,  // Visible only within the current login session.
		Global  // Visible to all user sessions.
	};

    class SingleInstance
    {
    public:
        explicit SingleInstance(SingleInstanceType type, const std::wstring& mutexName);
        ~SingleInstance();

        bool AlreadyRunning() const;

    private:
        HANDLE m_mutex = nullptr;
        bool m_alreadyRunning = false;
    };
}