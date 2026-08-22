#pragma once

#include <windows.h>

// ---------------------------------------------------------------------------
// Wraps the undocumented SetWindowCompositionAttribute API used to apply the
// acrylic/blur accent policy. Microsoft does not publish headers for this,
// so the structures/enums are redeclared here, matching what shows up in
// other projects that rely on the same trick (Windows Terminal, sws, etc).
//
// This is the ONLY file in the project that should know these low-level
// details — everything else talks to CompositionApi's public interface.
// ---------------------------------------------------------------------------


namespace Foca::Win32
{
    enum class AccentState : int
    {
        Disabled = 0,
        EnableGradient = 1,
        EnableTransparentGradient = 2,
        EnableBlurBehind = 3,
        EnableAcrylicBlurBehind = 4,
        EnableHostBackdrop = 5,
        Invalid = 6
    };

    class CompositionApi
    {
    public:
        // Returns true if SetWindowCompositionAttribute could be resolved from
        // user32.dll on this system. Safe to call repeatedly.
        static bool IsAvailable();

        // Applies an accent (blur/acrylic) policy to hWnd.
        //   color          - tint color (COLORREF, 0x00BBGGRR)
        //   opacityPercent - 0-100, how strongly the tint color is blended in
        static bool SetAccentPolicy(HWND hWnd, AccentState state, COLORREF color, BYTE opacityPercent);

    private:
        struct AccentPolicy
        {
            AccentState nAccentState;
            DWORD       nFlags;
            DWORD       nColor;
            DWORD       nAnimationId;
        };

        enum class WindowCompositionAttrib : int
        {
            AccentPolicy = 19
        };

        struct WindowCompositionAttribData
        {
            WindowCompositionAttrib Attrib;
            PVOID                   pvData;
            SIZE_T                  cbData;
        };

        using SetWindowCompositionAttributeFn = BOOL(WINAPI*)(HWND, WindowCompositionAttribData*);

        static SetWindowCompositionAttributeFn Resolve();
    };
}
