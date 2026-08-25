#pragma once

#include <windows.h>
#include <cstdint>

namespace WinMidiSetup::UI {

struct ThemeColors {
    // Obsidian Dark Canvas & Panels
    COLORREF background = RGB(14, 17, 23);          // #0E1117 Main Canvas
    COLORREF headerBg = RGB(22, 26, 34);           // #161A22 Frosted Header
    COLORREF headerBorder = RGB(35, 41, 54);       // #232936 Header Separator
    COLORREF masterPanelBg = RGB(24, 28, 38);      // #181C26 Master Ribbon Panel
    COLORREF masterPanelBorder = RGB(42, 48, 64);  // #2A3040 Master Panel Border

    // Device Cards
    COLORREF cardBg = RGB(27, 32, 44);             // #1B202C Elevated Glass Card
    COLORREF cardBgHover = RGB(33, 39, 53);        // #212735 Card Hover State
    COLORREF cardBorder = RGB(45, 53, 72);         // #2D3548 Card Border
    COLORREF cardBorderActive = RGB(79, 70, 229);  // #4F46E5 Active Card Glow
    COLORREF cardHeader = RGB(36, 43, 58);         // #242B3A Card Header Fill

    // Typography Hierarchy
    COLORREF textPrimary = RGB(248, 250, 252);     // #F8FAFC Pure White
    COLORREF textSecondary = RGB(148, 163, 184);   // #94A3B8 Slate Gray
    COLORREF textDim = RGB(100, 116, 139);         // #64748B Dim Slate
    COLORREF textMuted = RGB(71, 85, 105);         // #475569 Muted Subtext

    // Accent Palette
    COLORREF accentBlue = RGB(56, 189, 248);        // #38BDF8 Electric Sky Blue
    COLORREF accentIndigo = RGB(99, 102, 241);      // #6366F1 Modern Indigo
    COLORREF accentCyan = RGB(6, 182, 212);         // #06B6D4 Cyan
    COLORREF accentEmerald = RGB(16, 185, 129);     // #10B981 Active Emerald
    COLORREF accentPurple = RGB(167, 139, 250);     // #A78BFA Bluetooth Violet
    COLORREF accentAmber = RGB(245, 158, 11);       // #F59E0B Warning Amber
    COLORREF accentRed = RGB(239, 68, 68);          // #EF4444 Mute / Error Red

    // Control Elements
    COLORREF trackBg = RGB(38, 45, 60);            // #262D3C Slider Track Groove
    COLORREF trackFill = RGB(99, 102, 241);         // #6366F1 Slider Active Fill
    COLORREF thumbColor = RGB(255, 255, 255);       // #FFFFFF Slider Thumb Knob
    COLORREF toggleOffBg = RGB(45, 53, 70);         // #2D3546 Toggle Inactive
    COLORREF toggleOnBg = RGB(16, 185, 129);        // #10B981 Toggle Active
    COLORREF badgeBg = RGB(20, 24, 33);             // #141821 Metric Pill Background

    // Device Type Badges
    COLORREF badgeBgBluetooth = RGB(46, 16, 101);   // #2E1065 Violet Tint
    COLORREF badgeTextBluetooth = RGB(216, 180, 254);// #D8B4FE Violet Text
    COLORREF badgeBgSpeaker = RGB(8, 51, 68);       // #083344 Cyan Tint
    COLORREF badgeTextSpeaker = RGB(56, 189, 248);  // #38BDF8 Cyan Text
    COLORREF badgeBgVirtual = RGB(30, 27, 75);      // #1E1B4B Indigo Tint
    COLORREF badgeTextVirtual = RGB(165, 180, 252); // #A5B4FC Indigo Text
    COLORREF badgeBgHDMI = RGB(69, 26, 3);          // #451A03 Amber Tint
    COLORREF badgeTextHDMI = RGB(252, 211, 77);     // #FCD34D Amber Text

    // Studio VU Meters
    COLORREF meterBg = RGB(15, 18, 24);            // #0F1218 Meter Container
    COLORREF meterGreen = RGB(16, 185, 129);        // #10B981 Safe Range (< -6dB)
    COLORREF meterYellow = RGB(245, 158, 11);       // #F59E0B Warm Range (-6dB to -1dB)
    COLORREF meterRed = RGB(239, 68, 68);           // #EF4444 Clip Range (> -1dB)
    COLORREF meterPeakHold = RGB(255, 255, 255);    // #FFFFFF Peak Hold Bar
};

inline const ThemeColors& GetTheme() {
    static ThemeColors s_theme;
    return s_theme;
}

} // namespace WinMidiSetup::UI
