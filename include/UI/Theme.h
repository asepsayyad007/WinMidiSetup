#pragma once

#include <windows.h>
#include <cstdint>

namespace WinMidiSetup::UI {

struct ThemeColors {
    COLORREF background = RGB(18, 20, 24);         // #121418 Dark Charcoal
    COLORREF cardBg = RGB(28, 32, 38);            // #1C2026 Card Background
    COLORREF cardBorder = RGB(45, 52, 62);        // #2D343E Subtle Border
    COLORREF cardHeader = RGB(36, 42, 50);        // #242A32 Header Bar
    COLORREF textPrimary = RGB(240, 244, 248);    // #F0F4F8 White text
    COLORREF textSecondary = RGB(150, 160, 175);  // #96A0AF Muted text
    COLORREF textDim = RGB(100, 110, 125);        // #646E7D Dim text

    COLORREF accentBlue = RGB(0, 180, 255);       // #00B4FF Vibrant Cyan/Blue
    COLORREF accentGreen = RGB(16, 185, 129);     // #10B981 Emerald Green (Active)
    COLORREF accentRed = RGB(239, 68, 68);        // #EF4444 Red (Mute/Error)
    COLORREF accentAmber = RGB(245, 158, 11);     // #F59E0B Amber (Warning/Sync)
    COLORREF accentPurple = RGB(168, 85, 247);    // #A855F7 Purple (Bluetooth)

    COLORREF meterBg = RGB(12, 14, 16);           // #0C0E10 Meter Groove
    COLORREF meterGreen = RGB(34, 197, 94);       // #22C55E Normal Level (< -6dB)
    COLORREF meterYellow = RGB(234, 179, 8);      // #EAB308 Warning Level (-6dB to -1dB)
    COLORREF meterRed = RGB(239, 68, 68);         // #EF4444 Clip (> -1dB)
};

inline const ThemeColors& GetTheme() {
    static ThemeColors s_theme;
    return s_theme;
}

} // namespace WinMidiSetup::UI
