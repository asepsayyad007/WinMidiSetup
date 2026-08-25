#pragma once

#include "Audio/AudioBuffer.h"
#include <vector>
#include <atomic>
#include <cstdint>

namespace WinMidiSetup::Synchronization {

class DelayBuffer {
public:
    explicit DelayBuffer(uint32_t sampleRate = 48000, uint16_t channels = 2, double maxDelayMs = 2000.0);
    ~DelayBuffer() = default;

    void Configure(uint32_t sampleRate, uint16_t channels, double maxDelayMs = 2000.0);
    void Reset();

    // Set delay in milliseconds (optionally immediate without smoothing ramp)
    void SetDelayMs(double delayMs, bool immediate = false);
    double GetDelayMs() const { return m_targetDelayMs.load(); }

    // Process a block of audio through the delay line
    // Modifies 'buffer' in-place with delayed audio
    void Process(WinMidiSetup::Audio::AudioBufferFloat& buffer);

    // Process from input to output
    void Process(const WinMidiSetup::Audio::AudioBufferFloat& input, WinMidiSetup::Audio::AudioBufferFloat& output);

private:
    uint32_t m_sampleRate = 48000;
    uint16_t m_channels = 2;
    size_t m_capacityFrames = 96000; // 2 seconds at 48kHz
    std::vector<float> m_historyBuffer;

    size_t m_writePos = 0;
    std::atomic<double> m_targetDelayMs{0.0};
    double m_currentDelayFrames = 0.0; // Smoothed delay in frames
};

} // namespace WinMidiSetup::Synchronization
