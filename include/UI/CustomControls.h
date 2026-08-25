#pragma once

#include "UI/Theme.h"
#include <windows.h>
#include <string>

namespace WinMidiSetup::UI {

class CustomControls {
public:
    static void DrawHeroButton(
        HDC hdc, 
        const RECT& rect, 
        const std::wstring& text, 
        bool isRunning, 
        bool isHovered, 
        bool isPressed, 
        HFONT hFont
    );

    static void DrawToggleSwitch(
        HDC hdc, 
        const RECT& rect, 
        bool isChecked, 
        bool isHovered
    );

    static void DrawBadgePill(
        HDC hdc, 
        int x, 
        int y, 
        const std::wstring& text, 
        COLORREF bg, 
        COLORREF fg, 
        HFONT hFont
    );

    static void DrawCardFrame(
        HDC hdc, 
        const RECT& rect, 
        bool isHovered, 
        bool isActive
    );

    static void DrawSectionHeader(
        HDC hdc, 
        int x, 
        int y, 
        const std::wstring& title, 
        const std::wstring& subtitle, 
        HFONT hFontTitle, 
        HFONT hFontSub
    );
};

} // namespace WinMidiSetup::UI
