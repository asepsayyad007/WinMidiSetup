#pragma once

#include "Audio/IAudioSource.h"
#include "Audio/AudioCommon.h"
#include "Audio/FormatConverter.h"
#include "Audio/RingBufferFloat.h"
#include "Devices/AudioDeviceInfo.h"
#include <thread>
#include <atomic>
#include <string>
#include <vector>

namespace WinMidiSetup::Audio {

class WASAPILoopbackSource : public IAudioSource {
public:
    explicit WASAPILoopbackSource(const Devices::AudioDeviceInfo& captureTargetDevice);
    WASAPILoopbackSource(); // Default playback device loopback
    virtual ~WASAPILoopbackSource();

    bool Initialize(const AudioFormat& targetInternalFormat) override;
    void Shutdown() override;

    bool Start() override;
    void Stop() override;
    bool IsRunning() const override { return m_running.load(); }

    size_t ReadFrames(AudioBufferFloat& output, size_t requestedFrames) override;

    AudioFormat GetFormat() const override { return m_internalFormat; }
    AudioSourceType GetSourceType() const override { return AudioSourceType::WASAPILoopback; }
    std::string GetSourceName() const override;

    const Devices::AudioDeviceInfo& GetTargetDeviceInfo() const { return m_targetDevice; }

private:
    bool SetupCaptureClient();
    void CleanupCaptureClient();
    void CaptureThreadProc();

    Devices::AudioDeviceInfo m_targetDevice;
    bool m_useDefaultDevice = true;

    AudioFormat m_internalFormat;
    AudioFormat m_nativeCaptureFormat;

    std::atomic<bool> m_running{false};
    std::atomic<bool> m_stopThread{false};
    std::thread m_captureThread;

    Microsoft::WRL::ComPtr<IMMDevice> m_pDevice;
    Microsoft::WRL::ComPtr<IAudioClient> m_pAudioClient;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> m_pCaptureClient;
    HANDLE m_hCaptureEvent = nullptr;

    UINT32 m_bufferFrameCount = 0;
    FormatConverter m_formatConverter;
    std::unique_ptr<RingBufferFloat> m_captureRingBuffer;
    AudioBufferFloat m_tempFloatBuffer;
};

} // namespace WinMidiSetup::Audio
