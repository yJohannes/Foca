#include "pch.h"
#include "CompositionAPI.h"

namespace Foca::Overlay
{
    CompositionApi::SetWindowCompositionAttributeFn CompositionApi::Resolve()
    {
        static SetWindowCompositionAttributeFn fn = []() -> SetWindowCompositionAttributeFn
            {
                HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
                if (!hUser32)
                    return nullptr;

                return reinterpret_cast<SetWindowCompositionAttributeFn>(
                    GetProcAddress(hUser32, "SetWindowCompositionAttribute"));
            }();

        return fn;
    }

    bool CompositionApi::IsAvailable()
    {
        return Resolve() != nullptr;
    }

    bool CompositionApi::SetAccentPolicy(HWND hwnd, AccentState state, COLORREF color, BYTE opacityPercent)
    {
        auto fn = Resolve();
        if (!fn)
            return false;

        // sws packs opacity/255 into the top byte and BGR into the low 3 bytes.
        DWORD opacity255 = static_cast<DWORD>((opacityPercent / 100.0) * 255.0);
        DWORD colorRef = static_cast<DWORD>(color) & 0x00FFFFFF; // COLORREF is already 0x00BBGGRR

        AccentPolicy policy{};
        policy.nAccentState = state;
        policy.nFlags = 0;
        policy.nColor = (opacity255 << 24) | colorRef;
        policy.nAnimationId = 0;

        WindowCompositionAttribData data{ WindowCompositionAttrib::AccentPolicy, &policy, sizeof(policy) };
        return fn(hwnd, &data) != FALSE;
    }
}
