#pragma once

#include <Windows.h>
#include <string_view>

namespace Foca::Overlay
{
    class TextRenderer
    {
    public:
        TextRenderer();
        ~TextRenderer();

        TextRenderer(const TextRenderer&) = delete;
        TextRenderer& operator=(const TextRenderer&) = delete;

        void Draw(
            HDC hdc,
            int x,
            int y,
            std::wstring_view text) const;

        void Draw(
            HDC hdc,
            const RECT& rect,
            std::wstring_view text) const;

    private:
        HFONT m_font = nullptr;
    };
}