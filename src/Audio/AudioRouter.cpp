#include "Audio/AudioRouter.h"
#include "Logging/Logger.h"
#include <chrono>
#include <algorithm>
#include <timeapi.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

namespace WinMidiSetup::Audio {

AudioRouter::AudioRouter() {
    m_routerInternalFormat.sampleRate = 48000;
    m_routerInternalFormat.channels = 2;
    m_routerInternalFormat.sampleFormat = SampleFormat::Float32;
    m_sourceReadBuffer.Reserve(4800, 2);
}

AudioRouter::~AudioRouter() {
    Stop();
    ClearOutputDevices();
}

void AudioRouter::SetAudioSource(std::shared_ptr<IAudioSource> source) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_audioSource && m_audioSource->IsRunning()) {
        m_audioSource->Stop();
    }
    m_audioSource = source;
    if (m_audioSource) {
        m_routerInternalFormat = m_audioSource->GetFormat();
        if (m_state.load() == RouterState::Running) {
            m_audioSource->Start();
        }
    }
}

bool AudioRouter::AddOutputDevice(const Devices::AudioDeviceInfo& deviceInfo) {
    std::lock_guard<std::mutex> lock(m_mutex);

    // Check if already added
    for (const auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceInfo.id) {
            return true;
        }
    }

    auto channel = std::make_shared<OutputChannel>();
    channel->deviceInfo = deviceInfo;
    channel->enabled.store(true);
    channel->volume.store(1.0f);
    channel->muted.store(false);
    channel->delayMs.store(0.0);

    // Ring buffer holds ~500ms of audio
    size_t ringBufferFrames = deviceInfo.nativeFormat.sampleRate / 2;
    if (ringBufferFrames < 24000) ringBufferFrames = 24000;
    channel->ringBuffer = std::make_unique<RingBufferFloat>(ringBufferFrames, static_cast<uint16_t>(2));

    channel->delayBuffer = std::make_unique<Synchronization::DelayBuffer>(
        m_routerInternalFormat.sampleRate, 
        static_cast<uint16_t>(2), 
        2000.0
    );

    channel->resampler = std::make_unique<Synchronization::AudioResampler>(
        m_routerInternalFormat.sampleRate,
        deviceInfo.nativeFormat.sampleRate,
        static_cast<uint16_t>(2)
    );

    // Target ~40ms watermark
    size_t targetWatermark = (deviceInfo.nativeFormat.sampleRate * 40) / 1000;
    channel->driftEstimator = std::make_unique<Synchronization::ClockDriftEstimator>(targetWatermark);

    channel->renderer = std::make_unique<WASAPIRenderer>(deviceInfo);
    
    // Wire renderer callback to read from this channel's lock-free ring buffer
    std::weak_ptr<OutputChannel> weakChan = channel;
    bool initOk = channel->renderer->Initialize([weakChan](AudioBufferFloat& dest, size_t requestedFrames) -> size_t {
        auto ch = weakChan.lock();
        if (!ch || !ch->enabled.load() || ch->ringBuffer == nullptr) {
            dest.Resize(requestedFrames, 2);
            dest.Clear();
            return requestedFrames;
        }

        dest.Resize(requestedFrames, 2);
        size_t read = ch->ringBuffer->Read(dest.Data(), requestedFrames);
        if (read < requestedFrames) {
            // Zero pad remaining
            for (size_t f = read; f < requestedFrames; ++f) {
                dest.Sample(f, 0) = 0.0f;
                dest.Sample(f, 1) = 0.0f;
            }
        }
        return requestedFrames;
    });

    if (!initOk) {
        LOG_WARN("Could not initialize renderer for device: " << deviceInfo.friendlyName);
    }

    if (m_state.load() == RouterState::Running && initOk) {
        channel->renderer->Start();
    }

    m_channels.push_back(channel);
    LOG_INFO("Added output device to router: " << deviceInfo.friendlyName);
    return true;
}

bool AudioRouter::RemoveOutputDevice(const std::wstring& deviceId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = std::find_if(m_channels.begin(), m_channels.end(), [&](const std::shared_ptr<OutputChannel>& ch) {
        return ch->deviceInfo.id == deviceId;
    });

    if (it != m_channels.end()) {
        (*it)->renderer->Stop();
        (*it)->renderer->Shutdown();
        LOG_INFO("Removed output device from router: " << (*it)->deviceInfo.friendlyName);
        m_channels.erase(it);
        return true;
    }
    return false;
}

void AudioRouter::ClearOutputDevices() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& ch : m_channels) {
        ch->renderer->Stop();
        ch->renderer->Shutdown();
    }
    m_channels.clear();
    LOG_INFO("Cleared all output devices from router.");
}

bool AudioRouter::HasOutputDevice(const std::wstring& deviceId) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) return true;
    }
    return false;
}

void AudioRouter::SetDeviceEnabled(const std::wstring& deviceId, bool enabled) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) {
            ch->enabled.store(enabled);
            if (enabled && m_state.load() == RouterState::Running) {
                ch->renderer->Start();
            } else if (!enabled) {
                ch->renderer->Stop();
            }
            break;
        }
    }
}

bool AudioRouter::IsDeviceEnabled(const std::wstring& deviceId) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) return ch->enabled.load();
    }
    return false;
}

void AudioRouter::SetDeviceVolume(const std::wstring& deviceId, float volume) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) {
            ch->volume.store(std::clamp(volume, 0.0f, 1.0f));
            ch->renderer->SetVolume(ch->volume.load());
            break;
        }
    }
}

float AudioRouter::GetDeviceVolume(const std::wstring& deviceId) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) return ch->volume.load();
    }
    return 1.0f;
}

void AudioRouter::SetDeviceMute(const std::wstring& deviceId, bool muted) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) {
            ch->muted.store(muted);
            ch->renderer->SetMuted(muted);
            break;
        }
    }
}

bool AudioRouter::IsDeviceMuted(const std::wstring& deviceId) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) return ch->muted.load();
    }
    return false;
}

void AudioRouter::SetDeviceDelayMs(const std::wstring& deviceId, double delayMs) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) {
            ch->delayMs.store(delayMs);
            if (ch->delayBuffer) {
                ch->delayBuffer->SetDelayMs(delayMs);
            }
            break;
        }
    }
}

double AudioRouter::GetDeviceDelayMs(const std::wstring& deviceId) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& ch : m_channels) {
        if (ch->deviceInfo.id == deviceId) return ch->delayMs.load();
    }
    return 0.0;
}

void AudioRouter::SetMasterVolume(float volume) {
    m_masterVolume.store(std::clamp(volume, 0.0f, 1.0f));
}

void AudioRouter::SetMasterMute(bool muted) {
    m_masterMuted.store(muted);
}

bool AudioRouter::Start() {
    if (m_state.load() == RouterState::Running) return true;

    LOG_INFO("[Timeline] AudioRouter::Start() called. Transitioning to Starting state.");
    m_state.store(RouterState::Starting);

    if (m_audioSource) {
        LOG_INFO("[Timeline] Starting audio source: " << m_audioSource->GetSourceName());
        bool srcOk = m_audioSource->Start();
        LOG_INFO("[Timeline] Audio source start result: " << (srcOk ? "SUCCESS" : "FAILED / STANDBY"));
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        LOG_INFO("[Timeline] Starting renderers for " << m_channels.size() << " channel(s)...");
        for (auto& ch : m_channels) {
            if (ch && ch->enabled.load()) {
                if (ch->ringBuffer) ch->ringBuffer->Reset();
                if (ch->renderer) {
                    LOG_INFO("[Timeline] Starting renderer for: " << ch->deviceInfo.friendlyName);
                    ch->renderer->Start();
                }
            }
        }
    }

    m_stopThread = false;
    m_state.store(RouterState::Running);

    if (m_distributionThread.joinable()) {
        m_distributionThread.join();
    }
    m_distributionThread = std::thread(&AudioRouter::DistributionThreadProc, this);

    LOG_INFO("[Timeline] AudioRouter distribution thread spawned with " << m_channels.size() << " output device(s).");
    return true;
}

void AudioRouter::Pause() {
    if (m_state.load() != RouterState::Running) return;

    m_state.store(RouterState::Paused);
    if (m_audioSource) {
        m_audioSource->Stop();
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& ch : m_channels) {
        ch->renderer->Pause();
    }
    LOG_INFO("AudioRouter paused.");
}

void AudioRouter::Resume() {
    if (m_state.load() != RouterState::Paused) return;

    if (m_audioSource) {
        m_audioSource->Start();
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& ch : m_channels) {
        if (ch->enabled.load()) {
            ch->renderer->Start();
        }
    }
    m_state.store(RouterState::Running);
    LOG_INFO("AudioRouter resumed.");
}

void AudioRouter::Stop() {
    if (m_state.load() == RouterState::Stopped) return;

    m_state.store(RouterState::Stopping);
    m_stopThread = true;

    if (m_distributionThread.joinable()) {
        m_distributionThread.join();
    }

    if (m_audioSource) {
        m_audioSource->Stop();
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& ch : m_channels) {
            ch->renderer->Stop();
        }
    }

    m_masterPeakLeft.store(0.0f);
    m_masterPeakRight.store(0.0f);
    m_masterRmsLeft.store(0.0f);
    m_masterRmsRight.store(0.0f);

    m_state.store(RouterState::Stopped);
    LOG_INFO("AudioRouter stopped.");
}

void AudioRouter::DistributionThreadProc() {
    ScopedCoInitialize comInit(COINIT_MULTITHREADED);
    timeBeginPeriod(1);

    DWORD taskIndex = 0;
    HANDLE hMmcss = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);
    if (!hMmcss) {
        hMmcss = AvSetMmThreadCharacteristicsW(L"Playback", &taskIndex);
    }

    // Read in chunks of 480 frames (~10ms at 48kHz)
    constexpr size_t CHUNK_FRAMES = 480;
    m_sourceReadBuffer.Resize(CHUNK_FRAMES, 2);

    auto nextTick = std::chrono::steady_clock::now();

    while (!m_stopThread.load()) {
        if (m_state.load() != RouterState::Running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            nextTick = std::chrono::steady_clock::now();
            continue;
        }

        // 1. Read frames from source
        size_t framesRead = 0;
        if (m_audioSource) {
            framesRead = m_audioSource->ReadFrames(m_sourceReadBuffer, CHUNK_FRAMES);
        } else {
            m_sourceReadBuffer.Clear();
            framesRead = CHUNK_FRAMES;
        }

        if (framesRead == 0) {
            m_sourceReadBuffer.Clear();
            framesRead = CHUNK_FRAMES;
        }

        // 2. Apply Master Volume and calculate master metering
        float mVol = m_masterMuted.load() ? 0.0f : m_masterVolume.load();
        m_sourceReadBuffer.ApplyGain(mVol);

        float pL = 0, pR = 0, rL = 0, rR = 0;
        m_sourceReadBuffer.CalculatePeakLevels(pL, pR);
        m_sourceReadBuffer.CalculateRMSLevels(rL, rR);
        m_masterPeakLeft.store(pL, std::memory_order_relaxed);
        m_masterPeakRight.store(pR, std::memory_order_relaxed);
        m_masterRmsLeft.store(rL, std::memory_order_relaxed);
        m_masterRmsRight.store(rR, std::memory_order_relaxed);

        // 3. Fan-out to all channels
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto& ch : m_channels) {
                if (!ch->enabled.load() || !ch->ringBuffer) continue;

                // A. Apply per-channel delay buffer
                ch->stagingDelayedBuffer = m_sourceReadBuffer;
                if (ch->delayBuffer) {
                    ch->delayBuffer->Process(ch->stagingDelayedBuffer);
                }

                // B. Bit-perfect direct pass-through when sample rates match
                size_t outFrames = 0;
                uint32_t devRate = ch->deviceInfo.nativeFormat.sampleRate;
                if (devRate == 0 || devRate == m_routerInternalFormat.sampleRate) {
                    // Bit-perfect direct copy without polynomial resampling artifacts
                    ch->stagingResampledBuffer = ch->stagingDelayedBuffer;
                    outFrames = framesRead;
                } else if (ch->resampler) {
                    outFrames = ch->resampler->Process(ch->stagingDelayedBuffer, ch->stagingResampledBuffer);
                } else {
                    ch->stagingResampledBuffer = ch->stagingDelayedBuffer;
                    outFrames = framesRead;
                }

                // C. Write into lock-free SPSC ring buffer for device renderer thread
                if (outFrames > 0) {
                    ch->ringBuffer->Write(ch->stagingResampledBuffer.Data(), outFrames);
                }
            }
        }

        // Precise sleep pacing (~10ms)
        nextTick += std::chrono::microseconds(10000);
        auto now = std::chrono::steady_clock::now();
        if (nextTick > now) {
            std::this_thread::sleep_until(nextTick);
        } else {
            nextTick = now;
        }
    }

    if (hMmcss) {
        AvRevertMmThreadCharacteristics(hMmcss);
    }
    timeEndPeriod(1);
}

RouterStats AudioRouter::GetStats() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    RouterStats stats;
    stats.state = m_state.load();
    stats.sourceSampleRate = m_routerInternalFormat.sampleRate;
    stats.sourceChannels = m_routerInternalFormat.channels;
    stats.sourceName = m_audioSource ? m_audioSource->GetSourceName() : "(None)";
    stats.masterVolume = m_masterVolume.load();
    stats.masterMuted = m_masterMuted.load();
    stats.masterPeakLeft = m_masterPeakLeft.load();
    stats.masterPeakRight = m_masterPeakRight.load();
    stats.masterRmsLeft = m_masterRmsLeft.load();
    stats.masterRmsRight = m_masterRmsRight.load();
    stats.activeOutputsCount = 0;

    for (const auto& ch : m_channels) {
        OutputChannelStats chStats;
        chStats.deviceId = ch->deviceInfo.id;
        chStats.friendlyName = ch->deviceInfo.friendlyName;
        chStats.deviceType = ch->deviceInfo.GetDeviceTypeString();
        chStats.isEnabled = ch->enabled.load();
        chStats.isMuted = ch->muted.load();
        chStats.volume = ch->volume.load();
        chStats.delayMs = ch->delayMs.load();

        if (ch->renderer) {
            auto rStats = ch->renderer->GetStats();
            chStats.rendererState = rStats.state;
            chStats.sampleRate = rStats.sampleRate;
            chStats.estimatedLatencyMs = rStats.estimatedLatencyMs;
            chStats.underrunCount = rStats.underrunCount;
            chStats.peakLeft = rStats.peakLeft;
            chStats.peakRight = rStats.peakRight;
            chStats.rmsLeft = rStats.rmsLeft;
            chStats.rmsRight = rStats.rmsRight;
        }

        if (ch->driftEstimator) {
            chStats.driftPPM = ch->driftEstimator->GetDriftPPM();
        }

        if (chStats.isEnabled) {
            stats.activeOutputsCount++;
        }

        stats.channelStats.push_back(chStats);
    }

    return stats;
}

} // namespace WinMidiSetup::Audio
