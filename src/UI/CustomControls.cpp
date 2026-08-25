#include "UI/CustomControls.h"
#include <algorithm>

namespace WinMidiSetup::UI {

void CustomControls::DrawHeroButton(
    HDC hdc, 
    const RECT& rect, 
    const std::wstring& text, 
    bool isRunning, 
    bool isHovered, 
    bool isPressed, 
    HFONT hFont
) {
    const auto& theme = GetTheme();

    COLORREF bgTop, bgBottom, borderColor, textColor;
    if (isRunning) {
        // Active Running State: Glowing Emerald Green
        bgTop = isPressed ? RGB(4, 120, 87) : (isHovered ? RGB(16, 185, 129) : RGB(5, 150, 105));
        bgBottom = isPressed ? RGB(6, 95, 70) : (isHovered ? RGB(5, 150, 105) : RGB(4, 120, 87));
        borderColor = RGB(52, 211, 153);
        textColor = RGB(255, 255, 255);
    } else {
        // Idle Stopped State: Modern Electric Indigo -> Cyan
        bgTop = isPressed ? RGB(67, 56, 202) : (isHovered ? RGB(99, 102, 241) : RGB(79, 70, 229));
        bgBottom = isPressed ? RGB(55, 48, 163) : (isHovered ? RGB(79, 70, 229) : RGB(67, 56, 202));
        borderColor = isHovered ? RGB(129, 140, 248) : RGB(99, 102, 241);
        textColor = RGB(255, 255, 255);
    }

    // Gradient / Solid Fill with Rounded Rectangle
    HBRUSH bgBrush = CreateSolidBrush(bgTop);
    HPEN borderPen = CreatePen(PS_SOLID, 2, borderColor);
    HBRUSH oldB = static_cast<HBRUSH>(SelectObject(hdc, bgBrush));
    HPEN oldP = static_cast<HPEN>(SelectObject(hdc, borderPen));

    RoundRect(hdc, rect.left, rect.top, rect.right, rect.bottom, 10, 10);

    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(bgBrush);
    DeleteObject(borderPen);

    // Draw Crisp Text & Glyph
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, textColor);
    HFONT oldFont = static_cast<HFONT>(SelectObject(hdc, hFont));

    RECT textRect = rect;
    DrawTextW(hdc, text.c_str(), static_cast<int>(text.length()), &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, oldFont);
}

void CustomControls::DrawToggleSwitch(
    HDC hdc, 
    const RECT& rect, 
    bool isChecked, 
    bool isHovered
) {
    const auto& theme = GetTheme();

    COLORREF pillBg = isChecked ? (isHovered ? RGB(52, 211, 153) : theme.toggleOnBg) : (isHovered ? RGB(55, 65, 81) : theme.toggleOffBg);
    COLORREF borderColor = isChecked ? RGB(16, 185, 129) : RGB(75, 85, 99);

    HBRUSH pillBrush = CreateSolidBrush(pillBg);
    HPEN borderPen = CreatePen(PS_SOLID, 1, borderColor);
    HBRUSH oldB = static_cast<HBRUSH>(SelectObject(hdc, pillBrush));
    HPEN oldP = static_cast<HPEN>(SelectObject(hdc, borderPen));

    int radius = (rect.bottom - rect.top);
    RoundRect(hdc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);

    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(pillBrush);
    DeleteObject(borderPen);

    // Draw Thumb Circle
    int thumbSize = (rect.bottom - rect.top) - 6;
    if (thumbSize < 8) thumbSize = 8;
    int thumbX = isChecked ? (rect.right - 3 - thumbSize) : (rect.left + 3);
    int thumbY = rect.top + 3;

    HBRUSH thumbBrush = CreateSolidBrush(RGB(255, 255, 255));
    HPEN thumbPen = CreatePen(PS_SOLID, 1, RGB(220, 220, 220));
    oldB = static_cast<HBRUSH>(SelectObject(hdc, thumbBrush));
    oldP = static_cast<HPEN>(SelectObject(hdc, thumbPen));

    Ellipse(hdc, thumbX, thumbY, thumbX + thumbSize, thumbY + thumbSize);

    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(thumbBrush);
    DeleteObject(thumbPen);
}

void CustomControls::DrawBadgePill(
    HDC hdc, 
    int x, 
    int y, 
    const std::wstring& text, 
    COLORREF bg, 
    COLORREF fg, 
    HFONT hFont
) {
    HFONT oldF = static_cast<HFONT>(SelectObject(hdc, hFont));
    SIZE sz{};
    GetTextExtentPoint32W(hdc, text.c_str(), static_cast<int>(text.length()), &sz);

    int padX = 8;
    int padY = 3;
    RECT r = { x, y, x + sz.cx + (2 * padX), y + sz.cy + (2 * padY) };

    HBRUSH b = CreateSolidBrush(bg);
    HPEN p = CreatePen(PS_SOLID, 1, fg);
    HBRUSH oldB = static_cast<HBRUSH>(SelectObject(hdc, b));
    HPEN oldP = static_cast<HPEN>(SelectObject(hdc, p));

    RoundRect(hdc, r.left, r.top, r.right, r.bottom, 6, 6);

    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(b);
    DeleteObject(p);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    TextOutW(hdc, x + padX, y + padY, text.c_str(), static_cast<int>(text.length()));

    SelectObject(hdc, oldF);
}

void CustomControls::DrawCardFrame(
    HDC hdc, 
    const RECT& rect, 
    bool isHovered, 
    bool isActive
) {
    const auto& theme = GetTheme();

    COLORREF cardBg = isHovered ? theme.cardBgHover : theme.cardBg;
    COLORREF borderColor = isActive ? theme.cardBorderActive : (isHovered ? RGB(71, 85, 105) : theme.cardBorder);

    HBRUSH b = CreateSolidBrush(cardBg);
    HPEN p = CreatePen(PS_SOLID, isActive ? 2 : 1, borderColor);
    HBRUSH oldB = static_cast<HBRUSH>(SelectObject(hdc, b));
    HPEN oldP = static_cast<HPEN>(SelectObject(hdc, p));

    RoundRect(hdc, rect.left, rect.top, rect.right, rect.bottom, 10, 10);

    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(b);
    DeleteObject(p);
}

void CustomControls::DrawSectionHeader(
    HDC hdc, 
    int x, 
    int y, 
    const std::wstring& title, 
    const std::wstring& subtitle, 
    HFONT hFontTitle, 
    HFONT hFontSub
) {
    const auto& theme = GetTheme();
    SetBkMode(hdc, TRANSPARENT);

    SelectObject(hdc, hFontTitle);
    SetTextColor(hdc, theme.textPrimary);
    TextOutW(hdc, x, y, title.c_str(), static_cast<int>(title.length()));

    if (!subtitle.empty()) {
        SelectObject(hdc, hFontSub);
        SetTextColor(hdc, theme.textDim);
        TextOutW(hdc, x, y + 20, subtitle.c_str(), static_cast<int>(subtitle.length()));
    }
}

} // namespace WinMidiSetup::UI
