#include "Audio/WASAPILoopbackSource.h"
#include "Logging/Logger.h"
#include <chrono>

namespace WinMidiSetup::Audio {

WASAPILoopbackSource::WASAPILoopbackSource()
    : m_useDefaultDevice(true) {}

WASAPILoopbackSource::WASAPILoopbackSource(const Devices::AudioDeviceInfo& captureTargetDevice)
    : m_targetDevice(captureTargetDevice), m_useDefaultDevice(false) {}

WASAPILoopbackSource::~WASAPILoopbackSource() {
    Shutdown();
}

bool WASAPILoopbackSource::Initialize(const AudioFormat& targetInternalFormat) {
    m_internalFormat = targetInternalFormat;
    // 500ms ring buffer capacity
    size_t capacity = (m_internalFormat.sampleRate * 500) / 1000;
    m_captureRingBuffer = std::make_unique<RingBufferFloat>(capacity, m_internalFormat.channels);
    m_tempFloatBuffer.Reserve(4096, m_internalFormat.channels);
    return true;
}

void WASAPILoopbackSource::Shutdown() {
    Stop();
    CleanupCaptureClient();
    m_captureRingBuffer.reset();
}

std::string WASAPILoopbackSource::GetSourceName() const {
    if (m_useDefaultDevice) {
        return "System Default Audio (Loopback)";
    }
    return m_targetDevice.friendlyName.empty() ? "WASAPI Loopback" : m_targetDevice.friendlyName;
}

bool WASAPILoopbackSource::SetupCaptureClient() {
    CleanupCaptureClient();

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
        LOG_ERROR("CoCreateInstance MMDeviceEnumerator failed for Loopback: " << FormatAudioError(hr));
        return false;
    }

    if (m_useDefaultDevice || m_targetDevice.id.empty()) {
        hr = pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &m_pDevice);
        if (FAILED(hr)) {
            LOG_ERROR("GetDefaultAudioEndpoint failed for Loopback: " << FormatAudioError(hr));
            return false;
        }
    } else {
        hr = pEnumerator->GetDevice(m_targetDevice.id.c_str(), &m_pDevice);
        if (FAILED(hr)) {
            LOG_ERROR("GetDevice failed for Loopback (" << m_targetDevice.friendlyName << "): " << FormatAudioError(hr));
            return false;
        }
    }

    hr = m_pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &m_pAudioClient);
    if (FAILED(hr) || !m_pAudioClient) {
        LOG_ERROR("Activate IAudioClient failed for Loopback: " << FormatAudioError(hr));
        return false;
    }

    WAVEFORMATEX* pMixFormat = nullptr;
    hr = m_pAudioClient->GetMixFormat(&pMixFormat);
    if (FAILED(hr) || !pMixFormat) {
        LOG_ERROR("GetMixFormat failed for Loopback: " << FormatAudioError(hr));
        return false;
    }

    m_nativeCaptureFormat.sampleRate = pMixFormat->nSamplesPerSec;
    m_nativeCaptureFormat.channels = pMixFormat->nChannels;
    m_nativeCaptureFormat.bitsPerSample = pMixFormat->wBitsPerSample;

    if (pMixFormat->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
        m_nativeCaptureFormat.sampleFormat = SampleFormat::Float32;
    } else if (pMixFormat->wFormatTag == WAVE_FORMAT_PCM) {
        if (pMixFormat->wBitsPerSample == 16) m_nativeCaptureFormat.sampleFormat = SampleFormat::PcmInt16;
        else if (pMixFormat->wBitsPerSample == 24) m_nativeCaptureFormat.sampleFormat = SampleFormat::PcmInt24Packed;
        else if (pMixFormat->wBitsPerSample == 32) m_nativeCaptureFormat.sampleFormat = SampleFormat::PcmInt32;
    } else if (pMixFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto* pExt = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(pMixFormat);
        m_nativeCaptureFormat.channelMask = pExt->dwChannelMask;
        if (IsEqualGUID(pExt->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)) {
            m_nativeCaptureFormat.sampleFormat = SampleFormat::Float32;
        } else if (IsEqualGUID(pExt->SubFormat, KSDATAFORMAT_SUBTYPE_PCM)) {
            if (pExt->Samples.wValidBitsPerSample == 24 && pMixFormat->wBitsPerSample == 32) {
                m_nativeCaptureFormat.sampleFormat = SampleFormat::PcmInt24In32;
            } else if (pExt->Samples.wValidBitsPerSample == 24 && pMixFormat->wBitsPerSample == 24) {
                m_nativeCaptureFormat.sampleFormat = SampleFormat::PcmInt24Packed;
            } else if (pExt->Samples.wValidBitsPerSample == 16 || pMixFormat->wBitsPerSample == 16) {
                m_nativeCaptureFormat.sampleFormat = SampleFormat::PcmInt16;
            } else if (pExt->Samples.wValidBitsPerSample == 32 || pMixFormat->wBitsPerSample == 32) {
                m_nativeCaptureFormat.sampleFormat = SampleFormat::PcmInt32;
            }
        }
    }

    // Initialize WASAPI Loopback in shared timer-driven mode
    REFERENCE_TIME defPeriod = 100000;
    REFERENCE_TIME minPeriod = 30000;
    m_pAudioClient->GetDevicePeriod(&defPeriod, &minPeriod);

    hr = m_pAudioClient->Initialize(
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK,
        defPeriod,
        0,
        pMixFormat,
        nullptr
    );

    if (FAILED(hr)) {
        // Fallback with duration 0
        hr = m_pAudioClient->Initialize(
            AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_LOOPBACK,
            0,
            0,
            pMixFormat,
            nullptr
        );
    }

    CoTaskMemFree(pMixFormat);

    if (FAILED(hr)) {
        LOG_ERROR("IAudioClient::Initialize (Loopback) failed: " << FormatAudioError(hr));
        return false;
    }

    hr = m_pAudioClient->GetBufferSize(&m_bufferFrameCount);
    if (FAILED(hr) || m_bufferFrameCount == 0) {
        LOG_ERROR("GetBufferSize (Loopback) failed: " << FormatAudioError(hr));
        return false;
    }

    hr = m_pAudioClient->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(m_pCaptureClient.GetAddressOf()));
    if (FAILED(hr) || !m_pCaptureClient) {
        LOG_ERROR("GetService IAudioCaptureClient failed: " << FormatAudioError(hr));
        return false;
    }

    LOG_INFO("Configured WASAPI Loopback source: " << GetSourceName() << " | Native: " << m_nativeCaptureFormat.ToString());
    return true;
}

void WASAPILoopbackSource::CleanupCaptureClient() {
    if (m_pAudioClient) {
        m_pAudioClient->Stop();
    }
    m_pCaptureClient.Reset();
    m_pAudioClient.Reset();
    m_pDevice.Reset();

    if (m_hCaptureEvent) {
        CloseHandle(m_hCaptureEvent);
        m_hCaptureEvent = nullptr;
    }
}

bool WASAPILoopbackSource::Start() {
    if (m_running.load()) return true;

    if (!m_pAudioClient || !m_pCaptureClient) {
        if (!SetupCaptureClient()) {
            LOG_ERROR("SetupCaptureClient failed in WASAPILoopbackSource::Start.");
            return false;
        }
    }

    if (!m_pAudioClient || !m_pCaptureClient) {
        return false;
    }

    HRESULT hr = m_pAudioClient->Start();
    if (FAILED(hr)) {
        LOG_ERROR("IAudioClient::Start (Loopback) failed: " << FormatAudioError(hr));
        return false;
    }

    if (m_captureRingBuffer) {
        m_captureRingBuffer->Reset();
    }

    m_stopThread = false;
    m_running.store(true);

    if (m_captureThread.joinable()) {
        m_captureThread.join();
    }
    m_captureThread = std::thread(&WASAPILoopbackSource::CaptureThreadProc, this);

    LOG_INFO("WASAPILoopbackSource started capturing.");
    return true;
}

void WASAPILoopbackSource::Stop() {
    if (!m_running.load()) return;

    m_stopThread = true;
    if (m_hCaptureEvent) {
        SetEvent(m_hCaptureEvent);
    }

    if (m_captureThread.joinable()) {
        m_captureThread.join();
    }

    if (m_pAudioClient) {
        m_pAudioClient->Stop();
    }

    m_running.store(false);
    LOG_INFO("WASAPILoopbackSource stopped.");
}

void WASAPILoopbackSource::CaptureThreadProc() {
    ScopedCoInitialize comInit(COINIT_MULTITHREADED);

    DWORD taskIndex = 0;
    HANDLE hMmcss = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);
    if (!hMmcss) {
        hMmcss = AvSetMmThreadCharacteristicsW(L"Capture", &taskIndex);
    }

    LOG_DEBUG("Loopback capture thread started.");

    while (!m_stopThread.load()) {
        if (!m_pCaptureClient) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }

        UINT32 nextPacketSize = 0;
        HRESULT hr = m_pCaptureClient->GetNextPacketSize(&nextPacketSize);

        if (SUCCEEDED(hr) && nextPacketSize > 0) {
            while (SUCCEEDED(hr) && nextPacketSize > 0 && !m_stopThread.load()) {
                BYTE* pData = nullptr;
                UINT32 numFramesRead = 0;
                DWORD flags = 0;
                UINT64 devPos = 0, qpcPos = 0;

                hr = m_pCaptureClient->GetBuffer(&pData, &numFramesRead, &flags, &devPos, &qpcPos);
                if (SUCCEEDED(hr) && pData && numFramesRead > 0) {
                    if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
                        m_tempFloatBuffer.Resize(numFramesRead, m_internalFormat.channels);
                        m_tempFloatBuffer.Clear();
                    } else {
                        m_formatConverter.ConvertToFloat(pData, numFramesRead, m_nativeCaptureFormat, m_tempFloatBuffer);
                    }

                    if (m_captureRingBuffer) {
                        m_captureRingBuffer->Write(m_tempFloatBuffer.Data(), numFramesRead);
                    }

                    m_pCaptureClient->ReleaseBuffer(numFramesRead);
                } else {
                    break;
                }

                hr = m_pCaptureClient->GetNextPacketSize(&nextPacketSize);
            }
        } else {
            // Low-latency polling sleep
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    if (hMmcss) {
        AvRevertMmThreadCharacteristics(hMmcss);
    }
    LOG_DEBUG("Loopback capture thread exited.");
}

size_t WASAPILoopbackSource::ReadFrames(AudioBufferFloat& output, size_t requestedFrames) {
    if (!m_running.load() || requestedFrames == 0 || !m_captureRingBuffer) {
        output.Resize(requestedFrames, m_internalFormat.channels);
        output.Clear();
        return requestedFrames;
    }

    output.Resize(requestedFrames, m_internalFormat.channels);
    size_t available = m_captureRingBuffer->AvailableForRead();
    if (available == 0) {
        output.Clear();
        return requestedFrames;
    }

    size_t framesToRead = std::min(available, requestedFrames);
    size_t read = m_captureRingBuffer->Read(output.Data(), framesToRead);
    output.SetFrames(read);
    return read;
}

} // namespace WinMidiSetup::Audio
