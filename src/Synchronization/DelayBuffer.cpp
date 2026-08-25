#include "Synchronization/DelayBuffer.h"
#include <cmath>
#include <algorithm>

namespace WinMidiSetup::Synchronization {

DelayBuffer::DelayBuffer(uint32_t sampleRate, uint16_t channels, double maxDelayMs) {
    Configure(sampleRate, channels, maxDelayMs);
}

void DelayBuffer::Configure(uint32_t sampleRate, uint16_t channels, double maxDelayMs) {
    m_sampleRate = sampleRate > 0 ? sampleRate : 48000;
    m_channels = channels > 0 ? channels : 2;
    m_capacityFrames = static_cast<size_t>((maxDelayMs * m_sampleRate / 1000.0) + 4096);
    m_historyBuffer.assign(m_capacityFrames * m_channels, 0.0f);
    m_writePos = 0;
    m_currentDelayFrames = (m_targetDelayMs.load() * m_sampleRate) / 1000.0;
}

void DelayBuffer::Reset() {
    std::fill(m_historyBuffer.begin(), m_historyBuffer.end(), 0.0f);
    m_writePos = 0;
    m_currentDelayFrames = (m_targetDelayMs.load() * m_sampleRate) / 1000.0;
}

void DelayBuffer::SetDelayMs(double delayMs, bool immediate) {
    m_targetDelayMs.store(std::max(0.0, delayMs));
    if (immediate) {
        m_currentDelayFrames = (m_targetDelayMs.load() * m_sampleRate) / 1000.0;
    }
}

void DelayBuffer::Process(WinMidiSetup::Audio::AudioBufferFloat& buffer) {
    size_t frames = buffer.Frames();
    if (frames == 0) return;

    double targetFrames = (m_targetDelayMs.load() * m_sampleRate) / 1000.0;
    // Fast path: zero delay
    if (targetFrames <= 0.001 && m_currentDelayFrames <= 0.001) {
        // Write to history anyway so if delay increases later, we have valid recent samples
        for (size_t f = 0; f < frames; ++f) {
            for (uint16_t c = 0; c < m_channels; ++c) {
                m_historyBuffer[m_writePos * m_channels + c] = buffer.Sample(f, c);
            }
            m_writePos = (m_writePos + 1) % m_capacityFrames;
        }
        return;
    }

    // Delay smoothing factor (approx 20ms time constant)
    double smoothingCoeff = 1.0 - std::exp(-1.0 / (0.02 * m_sampleRate));

    for (size_t f = 0; f < frames; ++f) {
        // Smoothly interpolate current delay towards target delay
        m_currentDelayFrames += (targetFrames - m_currentDelayFrames) * smoothingCoeff;

        // Write incoming frame to circular history buffer
        for (uint16_t c = 0; c < m_channels; ++c) {
            m_historyBuffer[m_writePos * m_channels + c] = buffer.Sample(f, c);
        }

        // Calculate fractional read position
        double readPosExact = static_cast<double>(m_writePos) - m_currentDelayFrames;
        while (readPosExact < 0.0) {
            readPosExact += m_capacityFrames;
        }

        size_t idx0 = static_cast<size_t>(readPosExact) % m_capacityFrames;
        size_t idx1 = (idx0 + 1) % m_capacityFrames;
        float frac = static_cast<float>(readPosExact - std::floor(readPosExact));

        // Read interpolated delayed sample for each channel
        for (uint16_t c = 0; c < m_channels; ++c) {
            float s0 = m_historyBuffer[idx0 * m_channels + c];
            float s1 = m_historyBuffer[idx1 * m_channels + c];
            buffer.Sample(f, c) = s0 + frac * (s1 - s0);
        }

        m_writePos = (m_writePos + 1) % m_capacityFrames;
    }
}

void DelayBuffer::Process(const WinMidiSetup::Audio::AudioBufferFloat& input, WinMidiSetup::Audio::AudioBufferFloat& output) {
    output = input;
    Process(output);
}

} // namespace WinMidiSetup::Synchronization
