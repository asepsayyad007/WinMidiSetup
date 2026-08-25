#include "Audio/WASAPIRenderer.h"
#include "Logging/Logger.h"
#include <chrono>

namespace WinMidiSetup::Audio {

WASAPIRenderer::WASAPIRenderer(const Devices::AudioDeviceInfo& deviceInfo)
    : m_deviceInfo(deviceInfo) {}

WASAPIRenderer::~WASAPIRenderer() {
    Shutdown();
}

bool WASAPIRenderer::Initialize(AudioRenderCallback renderCallback) {
    if (m_state.load() != RendererState::Uninitialized && m_state.load() != RendererState::Stopped) {
        return false;
    }

    m_renderCallback = renderCallback;
    m_state.store(RendererState::Initializing);

    if (!SetupAudioClient()) {
        LOG_ERROR("Failed to setup audio client for: " << m_deviceInfo.friendlyName);
        m_state.store(RendererState::Failed);
        return false;
    }

    m_state.store(RendererState::Stopped);
    LOG_INFO("WASAPIRenderer initialized for: " << m_deviceInfo.friendlyName);
    return true;
}

void WASAPIRenderer::Shutdown() {
    Stop();
    CleanupAudioClient();
    m_state.store(RendererState::Uninitialized);
}

bool WASAPIRenderer::SetupAudioClient() {
    CleanupAudioClient();

    ScopedCoInitialize comInit(COINIT_MULTITHREADED);

    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> pEnumerator;
    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator),
        nullptr,
        CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator),
        reinterpret_cast<void**>(pEnumerator.GetAddressOf())
    );
    if (FAILED(hr)) {
        LOG_ERROR("CoCreateInstance MMDeviceEnumerator failed: " << FormatAudioError(hr));
        return false;
    }

    hr = pEnumerator->GetDevice(m_deviceInfo.id.c_str(), &m_pDevice);
    if (FAILED(hr)) {
        LOG_ERROR("GetDevice failed for " << m_deviceInfo.friendlyName << ": " << FormatAudioError(hr));
        return false;
    }

    hr = m_pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &m_pAudioClient);
    if (FAILED(hr)) {
        LOG_ERROR("Activate IAudioClient failed for " << m_deviceInfo.friendlyName << ": " << FormatAudioError(hr));
        return false;
    }

    WAVEFORMATEX* pMixFormat = nullptr;
    hr = m_pAudioClient->GetMixFormat(&pMixFormat);
    if (FAILED(hr) || !pMixFormat) {
        LOG_ERROR("GetMixFormat failed for " << m_deviceInfo.friendlyName << ": " << FormatAudioError(hr));
        return false;
    }

    // Configure format converter with device native mix format
    AudioFormat targetFmt;
    targetFmt.sampleRate = pMixFormat->nSamplesPerSec;
    targetFmt.channels = pMixFormat->nChannels;
    targetFmt.bitsPerSample = pMixFormat->wBitsPerSample;

    if (pMixFormat->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
        targetFmt.sampleFormat = SampleFormat::Float32;
    } else if (pMixFormat->wFormatTag == WAVE_FORMAT_PCM) {
        if (pMixFormat->wBitsPerSample == 16) targetFmt.sampleFormat = SampleFormat::PcmInt16;
        else if (pMixFormat->wBitsPerSample == 24) targetFmt.sampleFormat = SampleFormat::PcmInt24Packed;
        else if (pMixFormat->wBitsPerSample == 32) targetFmt.sampleFormat = SampleFormat::PcmInt32;
    } else if (pMixFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto* pExt = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(pMixFormat);
        targetFmt.channelMask = pExt->dwChannelMask;
        if (IsEqualGUID(pExt->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)) {
            targetFmt.sampleFormat = SampleFormat::Float32;
        } else if (IsEqualGUID(pExt->SubFormat, KSDATAFORMAT_SUBTYPE_PCM)) {
            if (pExt->Samples.wValidBitsPerSample == 24 && pMixFormat->wBitsPerSample == 32) {
                targetFmt.sampleFormat = SampleFormat::PcmInt24In32;
            } else if (pExt->Samples.wValidBitsPerSample == 24 && pMixFormat->wBitsPerSample == 24) {
                targetFmt.sampleFormat = SampleFormat::PcmInt24Packed;
            } else if (pExt->Samples.wValidBitsPerSample == 16 || pMixFormat->wBitsPerSample == 16) {
                targetFmt.sampleFormat = SampleFormat::PcmInt16;
            } else if (pExt->Samples.wValidBitsPerSample == 32 || pMixFormat->wBitsPerSample == 32) {
                targetFmt.sampleFormat = SampleFormat::PcmInt32;
            }
        }
    }
    m_formatConverter.SetTargetFormat(targetFmt);

    REFERENCE_TIME defPeriod = 100000, minPeriod = 30000;
    m_pAudioClient->GetDevicePeriod(&defPeriod, &minPeriod);
    if (defPeriod < 100000) defPeriod = 100000;

    // Standard shared mode initialization (works universally across Bluetooth A2DP, USB, HDMI, and Motherboard endpoints)
    hr = m_pAudioClient->Initialize(
        AUDCLNT_SHAREMODE_SHARED,
        0,
        defPeriod,
        0,
        pMixFormat,
        nullptr
    );

    if (FAILED(hr)) {
        // Fallback with duration 0
        hr = m_pAudioClient->Initialize(
            AUDCLNT_SHAREMODE_SHARED,
            0,
            0,
            0,
            pMixFormat,
            nullptr
        );
    }

    CoTaskMemFree(pMixFormat);

    if (FAILED(hr)) {
        LOG_ERROR("IAudioClient::Initialize failed for " << m_deviceInfo.friendlyName << ": " << FormatAudioError(hr));
        return false;
    }

    m_hAudioEvent = nullptr;

    hr = m_pAudioClient->GetBufferSize(&m_bufferFrameCount);
    if (FAILED(hr) || m_bufferFrameCount == 0) {
        LOG_ERROR("GetBufferSize failed: " << FormatAudioError(hr));
        return false;
    }

    hr = m_pAudioClient->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void**>(m_pRenderClient.GetAddressOf()));
    if (FAILED(hr)) {
        LOG_ERROR("GetService IAudioRenderClient failed: " << FormatAudioError(hr));
        return false;
    }

    // Optional IAudioClock for hardware clock tracking
    m_pAudioClient->GetService(__uuidof(IAudioClock), reinterpret_cast<void**>(m_pAudioClock.GetAddressOf()));
    if (m_pAudioClock) {
        UINT64 freq = 0;
        if (SUCCEEDED(m_pAudioClock->GetFrequency(&freq))) {
            m_clockFrequency.store(freq);
        }
    }

    REFERENCE_TIME streamLatency = 0;
    if (SUCCEEDED(m_pAudioClient->GetStreamLatency(&streamLatency))) {
        m_estimatedLatencyMs = (streamLatency / 10000.0) + (static_cast<double>(m_bufferFrameCount) * 1000.0 / targetFmt.sampleRate);
    } else {
        m_estimatedLatencyMs = static_cast<double>(m_bufferFrameCount) * 1000.0 / targetFmt.sampleRate;
    }

    // Pre-allocate conversion buffers to avoid allocations on real-time thread
    m_stagingFloatBuffer.Reserve(m_bufferFrameCount * 2, 2);
    m_rawConversionBuffer.resize(m_bufferFrameCount * 2 * targetFmt.BytesPerFrame());

    LOG_INFO("Configured WASAPI client: " << m_deviceInfo.friendlyName << " | Buffer=" << m_bufferFrameCount 
             << " frames (" << m_estimatedLatencyMs << " ms, " << (m_hAudioEvent ? "Event-driven" : "Timer-driven") 
             << ") | Format: " << targetFmt.ToString());
    return true;
}

void WASAPIRenderer::CleanupAudioClient() {
    if (m_pAudioClient) {
        m_pAudioClient->Stop();
    }
    m_pRenderClient.Reset();
    m_pAudioClock.Reset();
    m_pAudioClient.Reset();
    m_pDevice.Reset();

    if (m_hAudioEvent) {
        CloseHandle(m_hAudioEvent);
        m_hAudioEvent = nullptr;
    }
}

bool WASAPIRenderer::Start() {
    if (m_state.load() == RendererState::Running) return true;

    if (!m_pAudioClient || !m_pRenderClient) {
        if (!SetupAudioClient()) {
            LOG_WARN("SetupAudioClient failed for " << m_deviceInfo.friendlyName << ", entering auto-recovery mode in background.");
            m_state.store(RendererState::Recovering);
            m_stopThread = false;
            if (m_renderThread.joinable()) {
                m_renderThread.join();
            }
            m_renderThread = std::thread(&WASAPIRenderer::RenderThreadProc, this);
            return true;
        }
    }

    if (!m_pAudioClient || !m_pRenderClient) {
        m_state.store(RendererState::Recovering);
        m_stopThread = false;
        if (m_renderThread.joinable()) {
            m_renderThread.join();
        }
        m_renderThread = std::thread(&WASAPIRenderer::RenderThreadProc, this);
        return true;
    }

    // Pre-fill initial buffer with silence
    BYTE* pData = nullptr;
    HRESULT hr = m_pRenderClient->GetBuffer(m_bufferFrameCount, &pData);
    if (SUCCEEDED(hr) && pData) {
        m_pRenderClient->ReleaseBuffer(m_bufferFrameCount, AUDCLNT_BUFFERFLAGS_SILENT);
    }

    hr = m_pAudioClient->Start();
    if (FAILED(hr)) {
        LOG_WARN("IAudioClient::Start failed for " << m_deviceInfo.friendlyName << ", falling back to recovery.");
        m_state.store(RendererState::Recovering);
        m_stopThread = false;
        if (m_renderThread.joinable()) {
            m_renderThread.join();
        }
        m_renderThread = std::thread(&WASAPIRenderer::RenderThreadProc, this);
        return true;
    }

    m_stopThread = false;
    m_state.store(RendererState::Running);

    if (m_renderThread.joinable()) {
        m_renderThread.join();
    }
    m_renderThread = std::thread(&WASAPIRenderer::RenderThreadProc, this);

    LOG_INFO("WASAPIRenderer started for: " << m_deviceInfo.friendlyName);
    return true;
}

bool WASAPIRenderer::Pause() {
    if (m_state.load() != RendererState::Running) return false;

    m_state.store(RendererState::Paused);
    if (m_pAudioClient) {
        m_pAudioClient->Stop();
    }
    LOG_INFO("WASAPIRenderer paused: " << m_deviceInfo.friendlyName);
    return true;
}

void WASAPIRenderer::Stop() {
    if (m_state.load() == RendererState::Stopped || m_state.load() == RendererState::Uninitialized) return;

    m_stopThread = true;
    if (m_hAudioEvent) {
        SetEvent(m_hAudioEvent);
    }

    if (m_renderThread.joinable()) {
        m_renderThread.join();
    }

    if (m_pAudioClient) {
        m_pAudioClient->Stop();
        m_pAudioClient->Reset();
    }

    m_peakLeft.store(0.0f);
    m_peakRight.store(0.0f);
    m_rmsLeft.store(0.0f);
    m_rmsRight.store(0.0f);

    m_state.store(RendererState::Stopped);
    LOG_INFO("WASAPIRenderer stopped for: " << m_deviceInfo.friendlyName);
}

void WASAPIRenderer::RenderThreadProc() {
    ScopedCoInitialize comInit(COINIT_MULTITHREADED);

    // Register with Multimedia Class Scheduler Service (MMCSS)
    DWORD taskIndex = 0;
    HANDLE hMmcss = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);
    if (!hMmcss) {
        hMmcss = AvSetMmThreadCharacteristicsW(L"Playback", &taskIndex);
    }

    LOG_DEBUG("Render thread started for: " << m_deviceInfo.friendlyName);

    while (!m_stopThread.load()) {
        if (m_state.load() == RendererState::Recovering) {
            AttemptRecovery();
            continue;
        }

        if (m_hAudioEvent) {
            DWORD waitResult = WaitForSingleObject(m_hAudioEvent, 2000);
            if (m_stopThread.load()) break;

            if (waitResult == WAIT_TIMEOUT) {
                LOG_WARN("Audio event timeout on device: " << m_deviceInfo.friendlyName);
                continue;
            }
            if (waitResult != WAIT_OBJECT_0) continue;
        } else {
            // Timer-driven mode: sleep for ~5ms
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            if (m_stopThread.load()) break;
        }

        if (m_state.load() != RendererState::Running || !m_pAudioClient || !m_pRenderClient) {
            continue;
        }

        // Query current padding to determine how many frames we can write
        UINT32 padding = 0;
        HRESULT hr = m_pAudioClient->GetCurrentPadding(&padding);
        if (FAILED(hr)) {
            if (hr == AUDCLNT_E_DEVICE_INVALIDATED || hr == AUDCLNT_E_RESOURCES_INVALIDATED) {
                LOG_WARN("Device invalidated during GetCurrentPadding: " << m_deviceInfo.friendlyName);
                m_state.store(RendererState::Recovering);
            }
            continue;
        }

        UINT32 framesAvailable = m_bufferFrameCount - padding;
        if (framesAvailable == 0) {
            continue;
        }

        // Fetch audio frames via callback
        size_t framesRead = 0;
        if (m_renderCallback) {
            framesRead = m_renderCallback(m_stagingFloatBuffer, framesAvailable);
        }

        if (framesRead < framesAvailable) {
            m_underrunCount.fetch_add(1, std::memory_order_relaxed);
            // Zero-fill remaining frames
            if (framesRead == 0) {
                m_stagingFloatBuffer.Resize(framesAvailable, 2);
                m_stagingFloatBuffer.Clear();
            } else {
                size_t oldFrames = m_stagingFloatBuffer.Frames();
                m_stagingFloatBuffer.Resize(framesAvailable, 2);
                for (size_t f = oldFrames; f < framesAvailable; ++f) {
                    m_stagingFloatBuffer.Sample(f, 0) = 0.0f;
                    m_stagingFloatBuffer.Sample(f, 1) = 0.0f;
                }
            }
        }

        // Apply per-device volume & mute
        float vol = m_volume.load();
        bool muted = m_muted.load();
        if (muted) {
            vol = 0.0f;
        }
        m_stagingFloatBuffer.ApplyGain(vol);

        // Update real-time peak and RMS levels
        float pL = 0.0f, pR = 0.0f, rL = 0.0f, rR = 0.0f;
        m_stagingFloatBuffer.CalculatePeakLevels(pL, pR);
        m_stagingFloatBuffer.CalculateRMSLevels(rL, rR);
        m_peakLeft.store(pL, std::memory_order_relaxed);
        m_peakRight.store(pR, std::memory_order_relaxed);
        m_rmsLeft.store(rL, std::memory_order_relaxed);
        m_rmsRight.store(rR, std::memory_order_relaxed);

        // Convert float buffer to hardware target format
        BYTE* pBuffer = nullptr;
        hr = m_pRenderClient->GetBuffer(framesAvailable, &pBuffer);
        if (FAILED(hr)) {
            if (hr == AUDCLNT_E_DEVICE_INVALIDATED || hr == AUDCLNT_E_RESOURCES_INVALIDATED) {
                LOG_WARN("Device invalidated during GetBuffer: " << m_deviceInfo.friendlyName);
                m_state.store(RendererState::Recovering);
            }
            m_errorCount.fetch_add(1, std::memory_order_relaxed);
            continue;
        }

        size_t convertedBytes = m_formatConverter.Convert(
            m_stagingFloatBuffer, 
            pBuffer, 
            framesAvailable * m_formatConverter.GetTargetFormat().BytesPerFrame()
        );

        DWORD releaseFlags = (vol == 0.0f || convertedBytes == 0) ? AUDCLNT_BUFFERFLAGS_SILENT : 0;
        hr = m_pRenderClient->ReleaseBuffer(framesAvailable, releaseFlags);
        if (FAILED(hr)) {
            if (hr == AUDCLNT_E_DEVICE_INVALIDATED || hr == AUDCLNT_E_RESOURCES_INVALIDATED) {
                LOG_WARN("Device invalidated during ReleaseBuffer: " << m_deviceInfo.friendlyName);
                m_state.store(RendererState::Recovering);
            }
            m_errorCount.fetch_add(1, std::memory_order_relaxed);
            continue;
        }

        m_totalFramesRendered.fetch_add(framesAvailable, std::memory_order_relaxed);

        // Update clock position
        if (m_pAudioClock) {
            UINT64 pos = 0;
            if (SUCCEEDED(m_pAudioClock->GetPosition(&pos, nullptr))) {
                m_clockPosition.store(pos, std::memory_order_relaxed);
            }
        }
    }

    if (hMmcss) {
        AvRevertMmThreadCharacteristics(hMmcss);
    }
    LOG_DEBUG("Render thread exited for: " << m_deviceInfo.friendlyName);
}

void WASAPIRenderer::AttemptRecovery() {
    CleanupAudioClient();

    while (!m_stopThread.load() && m_state.load() == RendererState::Recovering) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        if (m_stopThread.load()) break;

        if (SetupAudioClient()) {
            BYTE* pData = nullptr;
            HRESULT hr = m_pRenderClient->GetBuffer(m_bufferFrameCount, &pData);
            if (SUCCEEDED(hr) && pData) {
                m_pRenderClient->ReleaseBuffer(m_bufferFrameCount, AUDCLNT_BUFFERFLAGS_SILENT);
            }
            hr = m_pAudioClient->Start();
            if (SUCCEEDED(hr)) {
                m_state.store(RendererState::Running);
                LOG_INFO("Successfully connected and resumed device: " << m_deviceInfo.friendlyName);
                return;
            }
        }
    }
}

RendererStats WASAPIRenderer::GetStats() const {
    RendererStats stats;
    stats.state = m_state.load();
    stats.sampleRate = m_formatConverter.GetTargetFormat().sampleRate;
    stats.bufferFrameCount = m_bufferFrameCount;
    stats.estimatedLatencyMs = m_estimatedLatencyMs;
    stats.totalFramesRendered = m_totalFramesRendered.load();
    stats.underrunCount = m_underrunCount.load();
    stats.errorCount = m_errorCount.load();
    stats.peakLeft = m_peakLeft.load();
    stats.peakRight = m_peakRight.load();
    stats.rmsLeft = m_rmsLeft.load();
    stats.rmsRight = m_rmsRight.load();
    stats.clockFrequency = m_clockFrequency.load();
    stats.clockPosition = m_clockPosition.load();
    return stats;
}

} // namespace WinMidiSetup::Audio
