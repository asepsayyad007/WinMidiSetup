#pragma once

#include "Audio/AudioBuffer.h"
#include <vector>
#include <cstdint>
#include <atomic>

namespace WinMidiSetup::Synchronization {

class AudioResampler {
public:
    AudioResampler(uint32_t inputSampleRate = 48000, uint32_t outputSampleRate = 48000, uint16_t channels = 2);
    ~AudioResampler() = default;

    void Configure(uint32_t inputSampleRate, uint32_t outputSampleRate, uint16_t channels);
    void Reset();

    // Set fine-tuning speed ratio (e.g. 1.00005 for +50 PPM drift correction)
    void SetDriftCorrectionRatio(double ratio) {
        m_driftRatio.store(std::clamp(ratio, 0.95, 1.05));
    }
    double GetDriftCorrectionRatio() const { return m_driftRatio.load(); }

    // Resamples 'input' into 'output'. Returns number of output frames generated.
    size_t Process(const WinMidiSetup::Audio::AudioBufferFloat& input, WinMidiSetup::Audio::AudioBufferFloat& output);

    // Calculate required input frames to produce 'requestedOutputFrames'
    size_t GetRequiredInputFrames(size_t requestedOutputFrames) const;

    uint32_t GetInputSampleRate() const { return m_inRate; }
    uint32_t GetOutputSampleRate() const { return m_outRate; }
    uint16_t GetChannels() const { return m_channels; }

private:
    uint32_t m_inRate = 48000;
    uint32_t m_outRate = 48000;
    uint16_t m_channels = 2;
    std::atomic<double> m_driftRatio{1.0};

    // Fractional phase accumulator and history state for 4-point Hermite interpolation
    double m_phase = 0.0;
    std::vector<float> m_history; // Stores last 3 frames for boundary continuity
};

} // namespace WinMidiSetup::Synchronization
