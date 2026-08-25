#pragma once

#include "Audio/AudioCommon.h"
#include "Audio/AudioBuffer.h"
#include "Audio/FormatConverter.h"
#include "Devices/AudioDeviceInfo.h"
#include <string>
#include <thread>
#include <atomic>
#include <functional>
#include <vector>

namespace WinMidiSetup::Audio {

enum class RendererState {
    Uninitialized,
    Initializing,
    Running,
    Paused,
    Recovering,
    Stopped,
    Failed
};

struct RendererStats {
    RendererState state = RendererState::Uninitialized;
    uint32_t sampleRate = 48000;
    uint32_t bufferFrameCount = 0;
    double estimatedLatencyMs = 0.0;
    uint64_t totalFramesRendered = 0;
    uint32_t underrunCount = 0;
    uint32_t errorCount = 0;
    float peakLeft = 0.0f;
    float peakRight = 0.0f;
    float rmsLeft = 0.0f;
    float rmsRight = 0.0f;
    uint64_t clockFrequency = 0;
    uint64_t clockPosition = 0;
};

// Callback to fetch audio frames: (AudioBufferFloat& outputBuffer, size_t requestedFrames) -> actualFramesProduced
using AudioRenderCallback = std::function<size_t(AudioBufferFloat&, size_t)>;

class WASAPIRenderer {
public:
    explicit WASAPIRenderer(const Devices::AudioDeviceInfo& deviceInfo);
    ~WASAPIRenderer();

    bool Initialize(AudioRenderCallback renderCallback);
    void Shutdown();

    bool Start();
    bool Pause();
    void Stop();

    RendererState GetState() const { return m_state.load(); }
    const Devices::AudioDeviceInfo& GetDeviceInfo() const { return m_deviceInfo; }
    RendererStats GetStats() const;

    // Volume & Mute control (linear 0.0 to 1.0)
    void SetVolume(float volume) { m_volume.store(std::clamp(volume, 0.0f, 1.0f)); }
    float GetVolume() const { return m_volume.load(); }

    void SetMuted(bool muted) { m_muted.store(muted); }
    bool IsMuted() const { return m_muted.load(); }

    // Latency delay in milliseconds (per-device sync compensation)
    void SetDelayMs(double delayMs) { m_delayMs.store(std::max(0.0, delayMs)); }
    double GetDelayMs() const { return m_delayMs.load(); }

    // Live Peak and RMS meters (atomic readout)
    void GetPeakLevels(float& outLeft, float& outRight) const {
        outLeft = m_peakLeft.load();
        outRight = m_peakRight.load();
    }

private:
    bool SetupAudioClient();
    void CleanupAudioClient();
    void RenderThreadProc();
    void AttemptRecovery();

    Devices::AudioDeviceInfo m_deviceInfo;
    AudioRenderCallback m_renderCallback;

    std::atomic<RendererState> m_state{RendererState::Uninitialized};
    std::atomic<bool> m_stopThread{false};
    std::thread m_renderThread;

    std::atomic<float> m_volume{1.0f};
    std::atomic<bool> m_muted{false};
    std::atomic<double> m_delayMs{0.0};

    // Live metering levels
    std::atomic<float> m_peakLeft{0.0f};
    std::atomic<float> m_peakRight{0.0f};
    std::atomic<float> m_rmsLeft{0.0f};
    std::atomic<float> m_rmsRight{0.0f};

    // Statistics
    std::atomic<uint64_t> m_totalFramesRendered{0};
    std::atomic<uint32_t> m_underrunCount{0};
    std::atomic<uint32_t> m_errorCount{0};
    std::atomic<uint64_t> m_clockFrequency{0};
    std::atomic<uint64_t> m_clockPosition{0};
    double m_estimatedLatencyMs = 0.0;
    uint32_t m_bufferFrameCount = 0;

    // WASAPI COM interfaces
    Microsoft::WRL::ComPtr<IMMDevice> m_pDevice;
    Microsoft::WRL::ComPtr<IAudioClient> m_pAudioClient;
    Microsoft::WRL::ComPtr<IAudioRenderClient> m_pRenderClient;
    Microsoft::WRL::ComPtr<IAudioClock> m_pAudioClock;
    HANDLE m_hAudioEvent = nullptr;

    FormatConverter m_formatConverter;
    AudioBufferFloat m_stagingFloatBuffer;
    std::vector<uint8_t> m_rawConversionBuffer;
};

} // namespace WinMidiSetup::Audio
