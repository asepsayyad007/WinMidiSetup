#pragma once

#include "Audio/IAudioSource.h"
#include <atomic>
#include <random>

namespace WinMidiSetup::Audio {

enum class ToneMode {
    SineWave,
    LeftChannelOnly,
    RightChannelOnly,
    AlternatingChannels,
    PinkNoise,
    SyncPulses,
    FrequencySweep
};

class TestToneSource : public IAudioSource {
public:
    TestToneSource();
    virtual ~TestToneSource() = default;

    bool Initialize(const AudioFormat& format) override;
    void Shutdown() override;

    bool Start() override;
    void Stop() override;
    bool IsRunning() const override { return m_running; }

    size_t ReadFrames(AudioBufferFloat& output, size_t requestedFrames) override;

    AudioFormat GetFormat() const override { return m_format; }
    AudioSourceType GetSourceType() const override { return AudioSourceType::TestTone; }
    std::string GetSourceName() const override { return "Test Tone Generator"; }

    // Configuration
    void SetToneMode(ToneMode mode) { m_mode = mode; }
    ToneMode GetToneMode() const { return m_mode; }

    void SetFrequency(float frequencyHz) { m_frequency = frequencyHz; }
    float GetFrequency() const { return m_frequency; }

    void SetAmplitude(float amplitude) { m_amplitude = amplitude; }
    float GetAmplitude() const { return m_amplitude; }

private:
    void GenerateSine(AudioBufferFloat& output, size_t frames);
    void GenerateLeftOnly(AudioBufferFloat& output, size_t frames);
    void GenerateRightOnly(AudioBufferFloat& output, size_t frames);
    void GenerateAlternating(AudioBufferFloat& output, size_t frames);
    void GeneratePinkNoise(AudioBufferFloat& output, size_t frames);
    void GenerateSyncPulses(AudioBufferFloat& output, size_t frames);
    void GenerateSweep(AudioBufferFloat& output, size_t frames);

    AudioFormat m_format;
    std::atomic<bool> m_running{false};
    std::atomic<ToneMode> m_mode{ToneMode::SineWave};
    std::atomic<float> m_frequency{1000.0f};
    std::atomic<float> m_amplitude{0.5f};

    // Synthesizer state
    double m_phase = 0.0;
    size_t m_frameCounter = 0;
    
    // Pink noise state (Paul Kellet's filter)
    float m_b0 = 0, m_b1 = 0, m_b2 = 0, m_b3 = 0, m_b4 = 0, m_b5 = 0, m_b6 = 0;
    std::mt19937 m_rng;
    std::uniform_real_distribution<float> m_dist{-1.0f, 1.0f};
};

} // namespace WinMidiSetup::Audio
