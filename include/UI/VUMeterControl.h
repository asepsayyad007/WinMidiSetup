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
        else m_levelL = std::max(0.0f, m_levelL - (dtSeconds * 1.5f)); // Decay

        if (targetR > m_levelR) m_levelR = targetR;
        else m_levelR = std::max(0.0f, m_levelR - (dtSeconds * 1.5f));

        // Peak Hold
        if (m_levelL > m_peakHoldL) {
            m_peakHoldL = m_levelL;
            m_peakHoldTimerL = 1.0f; // 1 second hold
        } else {
            m_peakHoldTimerL -= dtSeconds;
            if (m_peakHoldTimerL <= 0.0f) {
                m_peakHoldL = std::max(0.0f, m_peakHoldL - (dtSeconds * 2.0f));
            }
        }

        if (m_levelR > m_peakHoldR) {
            m_peakHoldR = m_levelR;
            m_peakHoldTimerR = 1.0f;
        } else {
            m_peakHoldTimerR -= dtSeconds;
            if (m_peakHoldTimerR <= 0.0f) {
                m_peakHoldR = std::max(0.0f, m_peakHoldR - (dtSeconds * 2.0f));
            }
        }
    }

    void Draw(HDC hdc, const RECT& rect) const {
        const auto& theme = GetTheme();
        int width = rect.right - rect.left;
        int height = rect.bottom - rect.top;
        if (width <= 0 || height <= 0) return;

        // Background groove
        HBRUSH bgBrush = CreateSolidBrush(theme.meterBg);
        FillRect(hdc, &rect, bgBrush);
        DeleteObject(bgBrush);

        int barHeight = (height - 4) / 2;
        if (barHeight < 2) barHeight = 2;

        RECT rectL = { rect.left + 2, rect.top + 1, rect.right - 2, rect.top + 1 + barHeight };
        RECT rectR = { rect.left + 2, rect.top + 3 + barHeight, rect.right - 2, rect.top + 3 + (2 * barHeight) };

        DrawChannelBar(hdc, rectL, m_levelL, m_peakHoldL);
        DrawChannelBar(hdc, rectR, m_levelR, m_peakHoldR);
    }

private:
    void DrawChannelBar(HDC hdc, const RECT& rect, float level, float peakHold) const {
        const auto& theme = GetTheme();
        int barWidth = rect.right - rect.left;
        if (barWidth <= 0) return;

        int filledWidth = static_cast<int>(std::clamp(level, 0.0f, 1.0f) * barWidth);
        if (filledWidth > 0) {
            // Draw segmented gradient zones
            int greenEnd = static_cast<int>(barWidth * 0.70f);
            int yellowEnd = static_cast<int>(barWidth * 0.90f);

            // Green section
            int gWidth = std::min(filledWidth, greenEnd);
            if (gWidth > 0) {
                RECT gRect = { rect.left, rect.top, rect.left + gWidth, rect.bottom };
                HBRUSH b = CreateSolidBrush(theme.meterGreen);
                FillRect(hdc, &gRect, b);
                DeleteObject(b);
            }

            // Yellow section
            if (filledWidth > greenEnd) {
                int yWidth = std::min(filledWidth, yellowEnd) - greenEnd;
                RECT yRect = { rect.left + greenEnd, rect.top, rect.left + greenEnd + yWidth, rect.bottom };
                HBRUSH b = CreateSolidBrush(theme.meterYellow);
                FillRect(hdc, &yRect, b);
                DeleteObject(b);
            }

            // Red section
            if (filledWidth > yellowEnd) {
                int rWidth = filledWidth - yellowEnd;
                RECT rRect = { rect.left + yellowEnd, rect.top, rect.left + yellowEnd + rWidth, rect.bottom };
                HBRUSH b = CreateSolidBrush(theme.meterRed);
                FillRect(hdc, &rRect, b);
                DeleteObject(b);
            }
        }

        // Draw Peak Hold tick
        int peakPos = static_cast<int>(std::clamp(peakHold, 0.0f, 1.0f) * barWidth);
        if (peakPos > 2) {
            int peakX = rect.left + peakPos - 1;
            RECT pRect = { peakX, rect.top, peakX + 2, rect.bottom };
            HBRUSH b = CreateSolidBrush(peakHold > 0.90f ? theme.meterRed : (peakHold > 0.70f ? theme.meterYellow : theme.meterGreen));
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
