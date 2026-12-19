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
        explicit SingleInstance(SingleInstanceType type, const std::wstring& mutex_name);
        ~SingleInstance();

        bool AlreadyRunning() const;

    private:
        HANDLE mutex_ = nullptr;
        bool already_running_ = false;
    };
}