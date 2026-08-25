#include "Synchronization/AudioResampler.h"
#include <cmath>
#include <algorithm>

namespace WinMidiSetup::Synchronization {

AudioResampler::AudioResampler(uint32_t inputSampleRate, uint32_t outputSampleRate, uint16_t channels) {
    Configure(inputSampleRate, outputSampleRate, channels);
}

void AudioResampler::Configure(uint32_t inputSampleRate, uint32_t outputSampleRate, uint16_t channels) {
    m_inRate = inputSampleRate > 0 ? inputSampleRate : 48000;
    m_outRate = outputSampleRate > 0 ? outputSampleRate : 48000;
    m_channels = channels > 0 ? channels : 2;
    m_driftRatio.store(1.0);
    Reset();
}

void AudioResampler::Reset() {
    m_phase = 0.0;
    m_history.assign(3 * m_channels, 0.0f); // 3 frames of history
}

size_t AudioResampler::GetRequiredInputFrames(size_t requestedOutputFrames) const {
    if (requestedOutputFrames == 0) return 0;
    double ratio = (static_cast<double>(m_inRate) / m_outRate) * m_driftRatio.load();
    return static_cast<size_t>(std::ceil(requestedOutputFrames * ratio)) + 4;
}

// 4-point Cubic Hermite Interpolation
static inline float Hermite4(float y0, float y1, float y2, float y3, float t) {
    float c0 = y1;
    float c1 = 0.5f * (y2 - y0);
    float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + c0;
}

size_t AudioResampler::Process(const WinMidiSetup::Audio::AudioBufferFloat& input, WinMidiSetup::Audio::AudioBufferFloat& output) {
    size_t inFrames = input.Frames();
    if (inFrames == 0) {
        output.Clear();
        return 0;
    }

    double ratio = (static_cast<double>(m_inRate) / m_outRate) * m_driftRatio.load();
    if (std::abs(ratio - 1.0) < 1e-7 && m_inRate == m_outRate) {
        // Fast path: 1:1 identical sample rate with 0 drift
        output = input;
        return inFrames;
    }

    // Estimate output frames
    size_t estimatedOutFrames = static_cast<size_t>((inFrames - m_phase) / ratio);
    if (estimatedOutFrames == 0) {
        estimatedOutFrames = 1;
    }
    output.Resize(estimatedOutFrames + 16, m_channels);

    // Build contiguous extended buffer with 3 historical frames prepended
    std::vector<float> extendedData( (3 + inFrames) * m_channels );
    // Copy history
    std::memcpy(extendedData.data(), m_history.data(), 3 * m_channels * sizeof(float));
    // Copy new input
    std::memcpy(extendedData.data() + (3 * m_channels), input.Data(), inFrames * m_channels * sizeof(float));

    auto getSample = [&](int64_t frameIdx, uint16_t ch) -> float {
        int64_t extIdx = frameIdx + 3;
        if (extIdx < 0) return extendedData[0 + ch];
        if (extIdx >= static_cast<int64_t>(3 + inFrames)) {
            return extendedData[(3 + inFrames - 1) * m_channels + ch];
        }
        return extendedData[extIdx * m_channels + ch];
    };

    size_t outFrameCount = 0;
    while (m_phase < inFrames) {
        int64_t baseIndex = static_cast<int64_t>(std::floor(m_phase));
        float frac = static_cast<float>(m_phase - baseIndex);

        for (uint16_t c = 0; c < m_channels; ++c) {
            float y0 = getSample(baseIndex - 1, c);
            float y1 = getSample(baseIndex + 0, c);
            float y2 = getSample(baseIndex + 1, c);
            float y3 = getSample(baseIndex + 2, c);

            output.Sample(outFrameCount, c) = Hermite4(y0, y1, y2, y3, frac);
        }

        outFrameCount++;
        m_phase += ratio;
    }

    // Normalize phase for next chunk
    m_phase -= inFrames;

    // Save last 3 frames of input as history for next block
    if (inFrames >= 3) {
        std::memcpy(m_history.data(), input.Data() + ((inFrames - 3) * m_channels), 3 * m_channels * sizeof(float));
    } else {
        // Shift history and append available frames
        size_t keep = 3 - inFrames;
        std::memmove(m_history.data(), m_history.data() + (inFrames * m_channels), keep * m_channels * sizeof(float));
        std::memcpy(m_history.data() + (keep * m_channels), input.Data(), inFrames * m_channels * sizeof(float));
    }

    output.SetFrames(outFrameCount);
    return outFrameCount;
}

} // namespace WinMidiSetup::Synchronization
