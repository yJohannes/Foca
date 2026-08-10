#include "pch.h"
#include "WindowsWindowPlatform.h"

namespace Foca::Windowing::Platform
{
	void CALLBACK WindowsWindowPlatform::WinEventProc(
        HWINEVENTHOOK hook,
        DWORD event,
        HWND hWnd,
        LONG idObject,
        LONG idChild,
        DWORD eventThread,
        DWORD eventTime
    )
	{
        if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF)
            return;

        if (!IsWindow(hWnd))
            return;

        switch (event)
        {
        case EVENT_OBJECT_CREATE:
            // A window object was created.
            break;

        case EVENT_OBJECT_SHOW:
            // Window became visible.
            break;

        case EVENT_OBJECT_HIDE:
            // Window became hidden.
            break;

        case EVENT_OBJECT_DESTROY:
            // Window was destroyed.
            break;

        case EVENT_SYSTEM_FOREGROUND:
            // Window became the foreground window.
            break;

        case EVENT_OBJECT_LOCATIONCHANGE:
            // Window's location changed.
            break;

        case EVENT_SYSTEM_MINIMIZESTART:
            // Window is being minimized.
            break;

        case EVENT_SYSTEM_MINIMIZEEND:
            // Window was restored.
            break;

        case EVENT_OBJECT_NAMECHANGE:
            // Window title/name changed.
            break;
        }

	}
}