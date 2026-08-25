#pragma once

#include "Audio/AudioCommon.h"
#include "Audio/IAudioSource.h"
#include "Audio/WASAPIRenderer.h"
#include "Audio/RingBufferFloat.h"
#include "Devices/AudioDeviceInfo.h"
#include "Synchronization/DelayBuffer.h"
#include "Synchronization/AudioResampler.h"
#include "Synchronization/ClockDriftEstimator.h"
#include <vector>
#include <memory>
#include <mutex>
#include <thread>
#include <atomic>
#include <string>

namespace WinMidiSetup::Audio {

enum class RouterState {
    Stopped,
    Starting,
    Running,
    Paused,
    Stopping,
    Error
};

struct OutputChannelStats {
    std::wstring deviceId;
    std::string friendlyName;
    std::string deviceType;
    bool isEnabled = true;
    bool isMuted = false;
    float volume = 1.0f;
    double delayMs = 0.0;
    RendererState rendererState = RendererState::Uninitialized;
    uint32_t sampleRate = 48000;
    double estimatedLatencyMs = 0.0;
    uint32_t underrunCount = 0;
    double driftPPM = 0.0;
    float peakLeft = 0.0f;
    float peakRight = 0.0f;
    float rmsLeft = 0.0f;
    float rmsRight = 0.0f;
};

struct RouterStats {
    RouterState state = RouterState::Stopped;
    uint32_t sourceSampleRate = 48000;
    uint16_t sourceChannels = 2;
    std::string sourceName;
    float masterVolume = 1.0f;
    bool masterMuted = false;
    float masterPeakLeft = 0.0f;
    float masterPeakRight = 0.0f;
    float masterRmsLeft = 0.0f;
    float masterRmsRight = 0.0f;
    size_t activeOutputsCount = 0;
    std::vector<OutputChannelStats> channelStats;
};

class AudioRouter {
public:
    AudioRouter();
    ~AudioRouter();

    // Source Configuration
    void SetAudioSource(std::shared_ptr<IAudioSource> source);
    std::shared_ptr<IAudioSource> GetAudioSource() const { return m_audioSource; }

    // Output Device Management
    bool AddOutputDevice(const Devices::AudioDeviceInfo& deviceInfo);
    bool RemoveOutputDevice(const std::wstring& deviceId);
    void ClearOutputDevices();
    bool HasOutputDevice(const std::wstring& deviceId) const;

    // Per-Device Controls
    void SetDeviceEnabled(const std::wstring& deviceId, bool enabled);
    bool IsDeviceEnabled(const std::wstring& deviceId) const;

    void SetDeviceVolume(const std::wstring& deviceId, float volume);
    float GetDeviceVolume(const std::wstring& deviceId) const;

    void SetDeviceMute(const std::wstring& deviceId, bool muted);
    bool IsDeviceMuted(const std::wstring& deviceId) const;

    void SetDeviceDelayMs(const std::wstring& deviceId, double delayMs);
    double GetDeviceDelayMs(const std::wstring& deviceId) const;

    // Master Controls
    void SetMasterVolume(float volume);
    float GetMasterVolume() const { return m_masterVolume.load(); }

    void SetMasterMute(bool muted);
    bool IsMasterMuted() const { return m_masterMuted.load(); }

    // Lifecycle
    bool Start();
    void Pause();
    void Resume();
    void Stop();

    RouterState GetState() const { return m_state.load(); }
    RouterStats GetStats() const;
    void GetMasterPeakLevels(float& left, float& right) const {
        left = m_masterPeakLeft.load();
        right = m_masterPeakRight.load();
    }

private:
    struct OutputChannel {
        Devices::AudioDeviceInfo deviceInfo;
        std::unique_ptr<WASAPIRenderer> renderer;
        std::unique_ptr<RingBufferFloat> ringBuffer;
        std::unique_ptr<Synchronization::DelayBuffer> delayBuffer;
        std::unique_ptr<Synchronization::AudioResampler> resampler;
        std::unique_ptr<Synchronization::ClockDriftEstimator> driftEstimator;
        std::atomic<bool> enabled{true};
        std::atomic<float> volume{1.0f};
        std::atomic<bool> muted{false};
        std::atomic<double> delayMs{0.0};

        AudioBufferFloat stagingDelayedBuffer;
        AudioBufferFloat stagingResampledBuffer;
    };

    void DistributionThreadProc();

    mutable std::mutex m_mutex;
    std::shared_ptr<IAudioSource> m_audioSource;
    std::vector<std::shared_ptr<OutputChannel>> m_channels;

    std::atomic<RouterState> m_state{RouterState::Stopped};
    std::atomic<bool> m_stopThread{false};
    std::thread m_distributionThread;

    std::atomic<float> m_masterVolume{1.0f};
    std::atomic<bool> m_masterMuted{false};

    std::atomic<float> m_masterPeakLeft{0.0f};
    std::atomic<float> m_masterPeakRight{0.0f};
    std::atomic<float> m_masterRmsLeft{0.0f};
    std::atomic<float> m_masterRmsRight{0.0f};

    AudioFormat m_routerInternalFormat;
    AudioBufferFloat m_sourceReadBuffer;
};

} // namespace WinMidiSetup::Audio
