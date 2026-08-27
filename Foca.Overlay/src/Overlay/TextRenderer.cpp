#include "pch.h"
#include "TextRenderer.h"

namespace Foca::Overlay
{
    TextRenderer::TextRenderer()
    {
        m_font = ::CreateFontW(
            18,                 // height
            0,                  // width
            0,                  // escapement
            0,                  // orientation
            FW_NORMAL,          // weight
            FALSE,              // italic
            FALSE,              // underline
            FALSE,              // strikeout
            DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE,
            L"Consolas"
        );
    }

    TextRenderer::~TextRenderer()
    {
        if (m_font)
            ::DeleteObject(m_font);
    }

    //void TextRenderer::Draw(
    //    HDC hdc,
    //    int x,
    //    int y,
    //    std::wstring_view text) const
    //{
    //    RECT rect{
    //        x,
    //        y,
    //        x + 1000,
    //        y + 1000
    //    };

    //    Draw(hdc, rect, text);
    //}

    void TextRenderer::Draw(
        HDC hdc,
        int x,
        int y,
        std::wstring_view text) const
    {
        if (!hdc || !m_font)
            return;

        RECT rect{
            x,
            y,
            x + 1000,
            y + 500
        };

        HGDIOBJ oldFont = ::SelectObject(hdc, m_font);

        // Calculate the text size first.
        RECT textRect = rect;

        ::DrawTextW(
            hdc,
            text.data(),
            static_cast<int>(text.size()),
            &textRect,
            DT_LEFT |
            DT_TOP |
            DT_NOPREFIX |
            DT_WORDBREAK |
            DT_CALCRECT
        );

        constexpr int padding = 8;

        RECT backgroundRect{
            textRect.left - padding,
            textRect.top - padding,
            textRect.right + padding,
            textRect.bottom + padding
        };

        // Background
        HBRUSH background = ::CreateSolidBrush(RGB(0, 0, 0));
        ::FillRect(hdc, &backgroundRect, background);
        ::DeleteObject(background);

        // Text
        ::SetBkMode(hdc, TRANSPARENT);
        ::SetTextColor(hdc, RGB(255, 255, 255));

        ::DrawTextW(
            hdc,
            text.data(),
            static_cast<int>(text.size()),
            &textRect,
            DT_LEFT |
            DT_TOP |
            DT_NOPREFIX |
            DT_WORDBREAK
        );

        ::SelectObject(hdc, oldFont);
    }

    void TextRenderer::Draw(
        HDC hdc,
        const RECT& rect,
        std::wstring_view text) const
    {
        if (!hdc || !m_font)
            return;

        HGDIOBJ oldFont = ::SelectObject(hdc, m_font);

        const int oldBkMode =
            ::SetBkMode(hdc, TRANSPARENT);

        const COLORREF oldColor =
            ::SetTextColor(hdc, RGB(255, 255, 255));

        ::DrawTextW(
            hdc,
            text.data(),
            static_cast<int>(text.size()),
            const_cast<RECT*>(&rect),
            DT_LEFT |
            DT_TOP |
            DT_NOPREFIX |
            DT_WORDBREAK
        );

        ::SetTextColor(hdc, oldColor);
        ::SetBkMode(hdc, oldBkMode);
        ::SelectObject(hdc, oldFont);
    }
}