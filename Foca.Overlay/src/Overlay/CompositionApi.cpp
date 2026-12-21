#include "pch.h"
#include "CompositionApi.h"

namespace Foca::Overlay
{
    CompositionApi::SetWindowCompositionAttributeFn CompositionApi::Resolve()
    {
        static SetWindowCompositionAttributeFn fn = []() -> SetWindowCompositionAttributeFn
            {
                HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
                if (!user32)
                    return nullptr;

                return reinterpret_cast<SetWindowCompositionAttributeFn>(
                    ::GetProcAddress(user32, "SetWindowCompositionAttribute"));
            }();

        return fn;
    }

    bool CompositionApi::IsAvailable()
    {
        return Resolve() != nullptr;
    }

    bool CompositionApi::SetAccentPolicy(HWND hwnd, AccentState state, COLORREF color, BYTE opacity_percent)
    {
        auto fn = Resolve();
        if (!fn)
            return false;

        // sws packs opacity/255 into the top byte and BGR into the low 3 bytes.
        DWORD alpha = static_cast<DWORD>((opacity_percent / 100.0) * 255.0);
        DWORD rgb = static_cast<DWORD>(color) & 0x00FFFFFF; // COLORREF is already 0x00BBGGRR

        AccentPolicy policy{};
        policy.nAccentState = state;
        policy.nFlags = 0;
        policy.nColor = (alpha << 24) | rgb;
        policy.nAnimationId = 0;

        WindowCompositionAttribData data{ WindowCompositionAttrib::AccentPolicy, &policy, sizeof(policy) };
        return fn(hwnd, &data) != FALSE;
    }
}
