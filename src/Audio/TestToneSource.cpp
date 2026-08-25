#include "Audio/TestToneSource.h"
#include <cmath>
#include <numbers>

namespace WinMidiSetup::Audio {

constexpr double TWO_PI = 6.28318530717958647692;

TestToneSource::TestToneSource()
    : m_rng(1337) {}

bool TestToneSource::Initialize(const AudioFormat& format) {
    m_format = format;
    m_phase = 0.0;
    m_frameCounter = 0;
    m_b0 = m_b1 = m_b2 = m_b3 = m_b4 = m_b5 = m_b6 = 0.0f;
    return true;
}

void TestToneSource::Shutdown() {
    Stop();
}

bool TestToneSource::Start() {
    m_running = true;
    return true;
}

void TestToneSource::Stop() {
    m_running = false;
}

size_t TestToneSource::ReadFrames(AudioBufferFloat& output, size_t requestedFrames) {
    if (!m_running || requestedFrames == 0) {
        output.Resize(requestedFrames, m_format.channels);
        output.Clear();
        return requestedFrames;
    }

    output.Resize(requestedFrames, m_format.channels);

    switch (m_mode.load()) {
        case ToneMode::SineWave:
            GenerateSine(output, requestedFrames);
            break;
        case ToneMode::LeftChannelOnly:
            GenerateLeftOnly(output, requestedFrames);
            break;
        case ToneMode::RightChannelOnly:
            GenerateRightOnly(output, requestedFrames);
            break;
        case ToneMode::AlternatingChannels:
            GenerateAlternating(output, requestedFrames);
            break;
        case ToneMode::PinkNoise:
            GeneratePinkNoise(output, requestedFrames);
            break;
        case ToneMode::SyncPulses:
            GenerateSyncPulses(output, requestedFrames);
            break;
        case ToneMode::FrequencySweep:
            GenerateSweep(output, requestedFrames);
            break;
    }

    m_frameCounter += requestedFrames;
    return requestedFrames;
}

void TestToneSource::GenerateSine(AudioBufferFloat& output, size_t frames) {
    double freq = m_frequency.load();
    double amp = m_amplitude.load();
    double phaseInc = (TWO_PI * freq) / m_format.sampleRate;
    uint16_t channels = m_format.channels;

    for (size_t f = 0; f < frames; ++f) {
        float sample = static_cast<float>(amp * std::sin(m_phase));
        m_phase += phaseInc;
        if (m_phase >= TWO_PI) m_phase -= TWO_PI;

        for (uint16_t c = 0; c < channels; ++c) {
            output.Sample(f, c) = sample;
        }
    }
}

void TestToneSource::GenerateLeftOnly(AudioBufferFloat& output, size_t frames) {
    double freq = m_frequency.load();
    double amp = m_amplitude.load();
    double phaseInc = (TWO_PI * freq) / m_format.sampleRate;
    uint16_t channels = m_format.channels;

    for (size_t f = 0; f < frames; ++f) {
        float sample = static_cast<float>(amp * std::sin(m_phase));
        m_phase += phaseInc;
        if (m_phase >= TWO_PI) m_phase -= TWO_PI;

        output.Sample(f, 0) = sample; // Left
        for (uint16_t c = 1; c < channels; ++c) {
            output.Sample(f, c) = 0.0f; // Silence
        }
    }
}

void TestToneSource::GenerateRightOnly(AudioBufferFloat& output, size_t frames) {
    double freq = m_frequency.load();
    double amp = m_amplitude.load();
    double phaseInc = (TWO_PI * freq) / m_format.sampleRate;
    uint16_t channels = m_format.channels;

    for (size_t f = 0; f < frames; ++f) {
        float sample = static_cast<float>(amp * std::sin(m_phase));
        m_phase += phaseInc;
        if (m_phase >= TWO_PI) m_phase -= TWO_PI;

        output.Sample(f, 0) = 0.0f; // Left silence
        if (channels >= 2) {
            output.Sample(f, 1) = sample; // Right
            for (uint16_t c = 2; c < channels; ++c) {
                output.Sample(f, c) = 0.0f;
            }
        }
    }
}

void TestToneSource::GenerateAlternating(AudioBufferFloat& output, size_t frames) {
    double freq = m_frequency.load();
    double amp = m_amplitude.load();
    double phaseInc = (TWO_PI * freq) / m_format.sampleRate;
    uint16_t channels = m_format.channels;
    size_t periodFrames = m_format.sampleRate; // 1 second per side

    for (size_t f = 0; f < frames; ++f) {
        float sample = static_cast<float>(amp * std::sin(m_phase));
        m_phase += phaseInc;
        if (m_phase >= TWO_PI) m_phase -= TWO_PI;

        size_t currentPos = (m_frameCounter + f) % (periodFrames * 2);
        bool isLeft = (currentPos < periodFrames);

        if (channels >= 2) {
            output.Sample(f, 0) = isLeft ? sample : 0.0f;
            output.Sample(f, 1) = isLeft ? 0.0f : sample;
            for (uint16_t c = 2; c < channels; ++c) {
                output.Sample(f, c) = 0.0f;
            }
        } else {
            output.Sample(f, 0) = sample;
        }
    }
}

void TestToneSource::GeneratePinkNoise(AudioBufferFloat& output, size_t frames) {
    float amp = m_amplitude.load() * 0.15f; // Scale down for comfort
    uint16_t channels = m_format.channels;

    for (size_t f = 0; f < frames; ++f) {
        float white = m_dist(m_rng);
        m_b0 = 0.99886f * m_b0 + white * 0.0555179f;
        m_b1 = 0.99332f * m_b1 + white * 0.0750759f;
        m_b2 = 0.96900f * m_b2 + white * 0.1538520f;
        m_b3 = 0.86650f * m_b3 + white * 0.3104856f;
        m_b4 = 0.55000f * m_b4 + white * 0.5329522f;
        m_b5 = -0.7616f * m_b5 - white * 0.0168980f;
        float pink = (m_b0 + m_b1 + m_b2 + m_b3 + m_b4 + m_b5 + m_b6 + white * 0.5362f) * amp;
        m_b6 = white * 0.115926f;

        for (uint16_t c = 0; c < channels; ++c) {
            output.Sample(f, c) = pink;
        }
    }
}

void TestToneSource::GenerateSyncPulses(AudioBufferFloat& output, size_t frames) {
    // 10ms 1000Hz burst at the start of every 1-second interval
    double amp = m_amplitude.load();
    double phaseInc = (TWO_PI * 1000.0) / m_format.sampleRate;
    size_t periodFrames = m_format.sampleRate;
    size_t burstFrames = m_format.sampleRate / 100; // 10ms
    uint16_t channels = m_format.channels;

    for (size_t f = 0; f < frames; ++f) {
        size_t posInPeriod = (m_frameCounter + f) % periodFrames;
        float sample = 0.0f;

        if (posInPeriod < burstFrames) {
            // Apply half-sine envelope to avoid click transients
            double env = std::sin((posInPeriod * std::numbers::pi) / burstFrames);
            sample = static_cast<float>(amp * env * std::sin(m_phase));
            m_phase += phaseInc;
            if (m_phase >= TWO_PI) m_phase -= TWO_PI;
        } else {
            m_phase = 0.0;
        }

        for (uint16_t c = 0; c < channels; ++c) {
            output.Sample(f, c) = sample;
        }
    }
}

void TestToneSource::GenerateSweep(AudioBufferFloat& output, size_t frames) {
    double amp = m_amplitude.load();
    size_t sweepDurationFrames = m_format.sampleRate * 5; // 5-second sweep
    uint16_t channels = m_format.channels;

    for (size_t f = 0; f < frames; ++f) {
        size_t sweepPos = (m_frameCounter + f) % sweepDurationFrames;
        double progress = static_cast<double>(sweepPos) / sweepDurationFrames;
        // Logarithmic sweep: 20 Hz to 20,000 Hz
        double currentFreq = 20.0 * std::pow(1000.0, progress);
        double phaseInc = (TWO_PI * currentFreq) / m_format.sampleRate;

        float sample = static_cast<float>(amp * std::sin(m_phase));
        m_phase += phaseInc;
        if (m_phase >= TWO_PI) m_phase -= TWO_PI;

        for (uint16_t c = 0; c < channels; ++c) {
            output.Sample(f, c) = sample;
        }
    }
}

} // namespace WinMidiSetup::Audio
