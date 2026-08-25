#pragma once

#include "Audio/AudioCommon.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace WinMidiSetup::Audio {

class AudioBufferFloat {
public:
    AudioBufferFloat() = default;
    AudioBufferFloat(size_t frames, uint16_t channels)
        : m_channels(channels > 0 ? channels : 2), m_frames(frames), m_data(frames * (channels > 0 ? channels : 2), 0.0f) {}

    void Resize(size_t frames, uint16_t channels) {
        m_channels = channels > 0 ? channels : 2;
        m_frames = frames;
        m_data.assign(frames * m_channels, 0.0f);
    }

    void Reserve(size_t maxFrames, uint16_t channels) {
        m_channels = channels > 0 ? channels : 2;
        m_data.reserve(maxFrames * m_channels);
    }

    void SetFrames(size_t frames) {
        m_frames = frames;
        if (m_data.size() < frames * m_channels) {
            m_data.resize(frames * m_channels, 0.0f);
        }
    }

    void Clear() {
        if (m_data.size() < m_frames * m_channels) {
            m_data.resize(m_frames * m_channels, 0.0f);
        }
        std::fill(m_data.begin(), m_data.begin() + (m_frames * m_channels), 0.0f);
    }

    float* Data() { return m_data.data(); }
    const float* Data() const { return m_data.data(); }

    size_t Frames() const { return m_frames; }
    uint16_t Channels() const { return m_channels; }
    size_t TotalSamples() const { return m_frames * m_channels; }
    size_t ByteSize() const { return m_frames * m_channels * sizeof(float); }

    float& Sample(size_t frame, uint16_t channel) {
        size_t idx = frame * m_channels + channel;
        if (idx >= m_data.size()) {
            m_data.resize(idx + 1, 0.0f);
        }
        return m_data[idx];
    }

    const float& Sample(size_t frame, uint16_t channel) const {
        size_t idx = frame * m_channels + channel;
        if (idx >= m_data.size()) {
            static const float s_zero = 0.0f;
            return s_zero;
        }
        return m_data[idx];
    }

    void ApplyGain(float gain) {
        if (gain == 1.0f) return;
        if (gain == 0.0f) {
            Clear();
            return;
        }
        size_t count = std::min(m_data.size(), m_frames * m_channels);
        for (size_t i = 0; i < count; ++i) {
            m_data[i] *= gain;
        }
    }

    // Calculate Peak levels [0.0, 1.0] for Left (0) and Right (1)
    void CalculatePeakLevels(float& outLeftPeak, float& outRightPeak) const {
        float peakL = 0.0f;
        float peakR = 0.0f;

        if (m_frames == 0 || m_data.empty()) {
            outLeftPeak = 0.0f;
            outRightPeak = 0.0f;
            return;
        }

        if (m_channels == 1) {
            for (size_t f = 0; f < m_frames && f < m_data.size(); ++f) {
                float val = std::fabs(m_data[f]);
                if (val > peakL) peakL = val;
            }
            peakR = peakL;
        } else if (m_channels >= 2) {
            for (size_t f = 0; f < m_frames; ++f) {
                size_t idx0 = f * m_channels + 0;
                size_t idx1 = f * m_channels + 1;
                if (idx1 < m_data.size()) {
                    float valL = std::fabs(m_data[idx0]);
                    float valR = std::fabs(m_data[idx1]);
                    if (valL > peakL) peakL = valL;
                    if (valR > peakR) peakR = valR;
                }
            }
        }

        outLeftPeak = std::min(1.0f, peakL);
        outRightPeak = std::min(1.0f, peakR);
    }

    // Calculate RMS levels for Left and Right
    void CalculateRMSLevels(float& outLeftRMS, float& outRightRMS) const {
        if (m_frames == 0 || m_data.empty()) {
            outLeftRMS = 0.0f;
            outRightRMS = 0.0f;
            return;
        }

        double sumSqL = 0.0;
        double sumSqR = 0.0;

        if (m_channels == 1) {
            for (size_t f = 0; f < m_frames && f < m_data.size(); ++f) {
                float val = m_data[f];
                sumSqL += val * val;
            }
            sumSqR = sumSqL;
        } else if (m_channels >= 2) {
            for (size_t f = 0; f < m_frames; ++f) {
                size_t idx0 = f * m_channels + 0;
                size_t idx1 = f * m_channels + 1;
                if (idx1 < m_data.size()) {
                    float valL = m_data[idx0];
                    float valR = m_data[idx1];
                    sumSqL += valL * valL;
                    sumSqR += valR * valR;
                }
            }
        }

        outLeftRMS = static_cast<float>(std::sqrt(sumSqL / m_frames));
        outRightRMS = static_cast<float>(std::sqrt(sumSqR / m_frames));
    }

private:
    uint16_t m_channels = 2;
    size_t m_frames = 0;
    std::vector<float> m_data;
};

} // namespace WinMidiSetup::Audio
