#pragma once

#include "UI/Theme.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace WinMidiSetup::UI {

class VUMeterControl {
public:
    VUMeterControl() = default;

    void UpdateLevels(float targetL, float targetR, float dtSeconds = 0.033f) {
        // Fast attack
        if (targetL > m_levelL) m_levelL = targetL;
        else m_levelL = std::max(0.0f, m_levelL - (dtSeconds * 1.8f)); // Smooth decay

        if (targetR > m_levelR) m_levelR = targetR;
        else m_levelR = std::max(0.0f, m_levelR - (dtSeconds * 1.8f));

        // Peak Hold Left
        if (m_levelL > m_peakHoldL) {
            m_peakHoldL = m_levelL;
            m_peakHoldTimerL = 1.2f; // 1.2 second hold
        } else {
            m_peakHoldTimerL -= dtSeconds;
            if (m_peakHoldTimerL <= 0.0f) {
                m_peakHoldL = std::max(0.0f, m_peakHoldL - (dtSeconds * 2.5f));
            }
        }

        // Peak Hold Right
        if (m_levelR > m_peakHoldR) {
            m_peakHoldR = m_levelR;
            m_peakHoldTimerR = 1.2f;
        } else {
            m_peakHoldTimerR -= dtSeconds;
            if (m_peakHoldTimerR <= 0.0f) {
                m_peakHoldR = std::max(0.0f, m_peakHoldR - (dtSeconds * 2.5f));
            }
        }
    }

    void Draw(HDC hdc, const RECT& rect, bool showLabels = false) const {
        const auto& theme = GetTheme();
        int width = rect.right - rect.left;
        int height = rect.bottom - rect.top;
        if (width <= 0 || height <= 0) return;

        // Outer rounded groove background
        HBRUSH bgBrush = CreateSolidBrush(theme.meterBg);
        HPEN borderPen = CreatePen(PS_SOLID, 1, theme.cardBorder);
        HBRUSH oldB = static_cast<HBRUSH>(SelectObject(hdc, bgBrush));
        HPEN oldP = static_cast<HPEN>(SelectObject(hdc, borderPen));

        RoundRect(hdc, rect.left, rect.top, rect.right, rect.bottom, 6, 6);

        SelectObject(hdc, oldB);
        SelectObject(hdc, oldP);
        DeleteObject(bgBrush);
        DeleteObject(borderPen);

        int channelGap = 3;
        int totalBarH = height - 8;
        int barHeight = totalBarH / 2;
        if (barHeight < 3) barHeight = 3;

        int leftX = rect.left + 6;
        int rightX = rect.right - 6;

        RECT rectL = { leftX, rect.top + 4, rightX, rect.top + 4 + barHeight };
        RECT rectR = { leftX, rect.top + 4 + barHeight + channelGap, rightX, rect.top + 4 + (2 * barHeight) + channelGap };

        DrawSegmentedBar(hdc, rectL, m_levelL, m_peakHoldL);
        DrawSegmentedBar(hdc, rectR, m_levelR, m_peakHoldR);

        if (showLabels) {
            // Draw small dB markings
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, theme.textMuted);
            // Draw subtle tick markings
        }
    }

private:
    void DrawSegmentedBar(HDC hdc, const RECT& rect, float level, float peakHold) const {
        const auto& theme = GetTheme();
        int barWidth = rect.right - rect.left;
        int barHeight = rect.bottom - rect.top;
        if (barWidth <= 0 || barHeight <= 0) return;

        constexpr int NUM_SEGMENTS = 24;
        int segSpacing = 2;
        int totalSpacing = (NUM_SEGMENTS - 1) * segSpacing;
        float segWidth = static_cast<float>(barWidth - totalSpacing) / NUM_SEGMENTS;
        if (segWidth < 2.0f) segWidth = 2.0f;

        float clampedLvl = std::clamp(level, 0.0f, 1.0f);
        int activeSegments = static_cast<int>(std::round(clampedLvl * NUM_SEGMENTS));

        for (int i = 0; i < NUM_SEGMENTS; ++i) {
            int segLeft = rect.left + static_cast<int>(i * (segWidth + segSpacing));
            int segRight = segLeft + static_cast<int>(segWidth);
            RECT segRect = { segLeft, rect.top, segRight, rect.bottom };

            float segRatio = static_cast<float>(i + 1) / NUM_SEGMENTS;
            COLORREF segColor;
            if (segRatio > 0.90f) {
                segColor = theme.meterRed; // Red zone (> -1dB)
            } else if (segRatio > 0.70f) {
                segColor = theme.meterYellow; // Amber zone (-6dB to -1dB)
            } else {
                segColor = theme.meterGreen; // Green zone (Normal)
            }

            if (i < activeSegments) {
                // Lit segment
                HBRUSH b = CreateSolidBrush(segColor);
                FillRect(hdc, &segRect, b);
                DeleteObject(b);
            } else {
                // Dim unlit segment
                COLORREF dimColor = RGB(
                    GetRValue(segColor) / 7,
                    GetGValue(segColor) / 7,
                    GetBValue(segColor) / 7
                );
                HBRUSH b = CreateSolidBrush(dimColor);
                FillRect(hdc, &segRect, b);
                DeleteObject(b);
            }
        }

        // Draw floating Peak Hold tick
        float clampedPeak = std::clamp(peakHold, 0.0f, 1.0f);
        int peakSeg = static_cast<int>(std::round(clampedPeak * NUM_SEGMENTS)) - 1;
        if (peakSeg >= 0 && peakSeg < NUM_SEGMENTS) {
            int segLeft = rect.left + static_cast<int>(peakSeg * (segWidth + segSpacing));
            int segRight = segLeft + static_cast<int>(segWidth);
            RECT pRect = { segLeft, rect.top, segRight, rect.bottom };

            HBRUSH b = CreateSolidBrush(theme.meterPeakHold);
            FillRect(hdc, &pRect, b);
            DeleteObject(b);
        }
    }

    float m_levelL = 0.0f;
    float m_levelR = 0.0f;
    float m_peakHoldL = 0.0f;
    float m_peakHoldR = 0.0f;
    float m_peakHoldTimerL = 0.0f;
    float m_peakHoldTimerR = 0.0f;
};

} // namespace WinMidiSetup::UI
