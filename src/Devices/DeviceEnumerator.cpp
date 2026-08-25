#include "Devices/DeviceEnumerator.h"
#include "Logging/Logger.h"
#include <propsys.h>
#include <propvarutil.h>
#include <algorithm>

namespace WinMidiSetup::Devices {

DeviceEnumerator::DeviceEnumerator() = default;

DeviceEnumerator::~DeviceEnumerator() {
    Shutdown();
}

bool DeviceEnumerator::Initialize() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_initialized) return true;

    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator),
        nullptr,
        CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator),
        reinterpret_cast<void**>(m_pEnumerator.GetAddressOf())
    );

    if (FAILED(hr)) {
        LOG_ERROR("Failed to create MMDeviceEnumerator: " << Audio::FormatAudioError(hr));
        return false;
    }

    m_pNotificationClient.Attach(new DeviceNotificationClient());
    SetupNotificationHandlers();

    hr = m_pEnumerator->RegisterEndpointNotificationCallback(m_pNotificationClient.Get());
    if (FAILED(hr)) {
        LOG_WARN("Failed to register endpoint notification callback: " << Audio::FormatAudioError(hr));
    }

    m_initialized = true;
    LOG_INFO("DeviceEnumerator initialized successfully.");
    return true;
}

void DeviceEnumerator::Shutdown() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_initialized) return;

    if (m_pEnumerator && m_pNotificationClient) {
        m_pEnumerator->UnregisterEndpointNotificationCallback(m_pNotificationClient.Get());
    }
    m_pNotificationClient.Reset();
    m_pEnumerator.Reset();
    m_cachedDevices.clear();
    m_initialized = false;
    LOG_INFO("DeviceEnumerator shut down.");
}

void DeviceEnumerator::SetupNotificationHandlers() {
    if (!m_pNotificationClient) return;

    m_pNotificationClient->SetOnDeviceStateChanged([this](const std::wstring& /*id*/, DWORD /*state*/) {
        EnumeratePlaybackDevices();
    });

    m_pNotificationClient->SetOnDeviceAdded([this](const std::wstring& /*id*/) {
        EnumeratePlaybackDevices();
    });

    m_pNotificationClient->SetOnDeviceRemoved([this](const std::wstring& /*id*/) {
        EnumeratePlaybackDevices();
    });

    m_pNotificationClient->SetOnDefaultDeviceChanged([this](EDataFlow flow, ERole /*role*/, const std::wstring& /*id*/) {
        if (flow == eRender) {
            EnumeratePlaybackDevices();
        }
    });
}

std::vector<AudioDeviceInfo> DeviceEnumerator::EnumeratePlaybackDevices() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_pEnumerator) {
        if (!m_initialized) {
            HRESULT hr = CoCreateInstance(
                __uuidof(MMDeviceEnumerator),
                nullptr,
                CLSCTX_ALL,
                __uuidof(IMMDeviceEnumerator),
                reinterpret_cast<void**>(m_pEnumerator.GetAddressOf())
            );
            if (FAILED(hr)) {
                LOG_ERROR("CoCreateInstance MMDeviceEnumerator failed: " << Audio::FormatAudioError(hr));
                return {};
            }
        } else {
            return {};
        }
    }

    // Get default playback and communication device IDs
    std::wstring defaultPlaybackId;
    std::wstring defaultCommId;
    {
        Microsoft::WRL::ComPtr<IMMDevice> pDefaultDevice;
        if (SUCCEEDED(m_pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDefaultDevice))) {
            LPWSTR pId = nullptr;
            if (SUCCEEDED(pDefaultDevice->GetId(&pId)) && pId) {
                defaultPlaybackId = pId;
                CoTaskMemFree(pId);
            }
        }
        Microsoft::WRL::ComPtr<IMMDevice> pCommDevice;
        if (SUCCEEDED(m_pEnumerator->GetDefaultAudioEndpoint(eRender, eCommunications, &pCommDevice))) {
            LPWSTR pId = nullptr;
            if (SUCCEEDED(pCommDevice->GetId(&pId)) && pId) {
                defaultCommId = pId;
                CoTaskMemFree(pId);
            }
        }
    }

    Microsoft::WRL::ComPtr<IMMDeviceCollection> pCollection;
    HRESULT hr = m_pEnumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &pCollection);
    if (FAILED(hr)) {
        LOG_ERROR("EnumAudioEndpoints failed: " << Audio::FormatAudioError(hr));
        return {};
    }

    UINT count = 0;
    pCollection->GetCount(&count);
    std::vector<AudioDeviceInfo> devices;
    devices.reserve(count);

    for (UINT i = 0; i < count; ++i) {
        Microsoft::WRL::ComPtr<IMMDevice> pDevice;
        hr = pCollection->Item(i, &pDevice);
        if (SUCCEEDED(hr) && pDevice) {
            AudioDeviceInfo info = ParseDeviceInfo(pDevice, defaultPlaybackId, defaultCommId);
            devices.push_back(info);
        }
    }

    m_cachedDevices = devices;
    LOG_INFO("Discovered " << devices.size() << " active playback endpoint(s).");

    return devices;
}

std::vector<AudioDeviceInfo> DeviceEnumerator::GetCachedDevices() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_cachedDevices;
}

std::optional<AudioDeviceInfo> DeviceEnumerator::FindDeviceById(const std::wstring& id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& dev : m_cachedDevices) {
        if (dev.id == id) {
            return dev;
        }
    }
    return std::nullopt;
}

std::optional<AudioDeviceInfo> DeviceEnumerator::FindDeviceByName(const std::string& friendlyName) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& dev : m_cachedDevices) {
        if (dev.friendlyName == friendlyName) {
            return dev;
        }
    }
    return std::nullopt;
}

std::optional<AudioDeviceInfo> DeviceEnumerator::GetDefaultPlaybackDevice() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& dev : m_cachedDevices) {
        if (dev.isDefaultPlayback) {
            return dev;
        }
    }
    if (!m_cachedDevices.empty()) {
        return m_cachedDevices.front();
    }
    return std::nullopt;
}

HRESULT DeviceEnumerator::GetIMMDevice(const std::wstring& id, Microsoft::WRL::ComPtr<IMMDevice>& outDevice) const {
    if (!m_pEnumerator) return E_POINTER;
    return m_pEnumerator->GetDevice(id.c_str(), &outDevice);
}

HRESULT DeviceEnumerator::GetDefaultIMMDevice(Microsoft::WRL::ComPtr<IMMDevice>& outDevice) const {
    if (!m_pEnumerator) return E_POINTER;
    return m_pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &outDevice);
}

AudioDeviceInfo DeviceEnumerator::ParseDeviceInfo(Microsoft::WRL::ComPtr<IMMDevice> pDevice,
                                                   const std::wstring& defaultPlaybackId,
                                                   const std::wstring& defaultCommId) {
    AudioDeviceInfo info;

    // Get Device ID
    LPWSTR pId = nullptr;
    if (SUCCEEDED(pDevice->GetId(&pId)) && pId) {
        info.id = pId;
        info.idUtf8 = Audio::WideToUtf8(pId);
        CoTaskMemFree(pId);
    }

    info.isDefaultPlayback = (!defaultPlaybackId.empty() && info.id == defaultPlaybackId);
    info.isDefaultCommunication = (!defaultCommId.empty() && info.id == defaultCommId);

    // Get State
    DWORD state = 0;
    if (SUCCEEDED(pDevice->GetState(&state))) {
        switch (state) {
            case DEVICE_STATE_ACTIVE: info.state = EndpointState::Active; break;
            case DEVICE_STATE_DISABLED: info.state = EndpointState::Disabled; break;
            case DEVICE_STATE_NOTPRESENT: info.state = EndpointState::NotPresent; break;
            case DEVICE_STATE_UNPLUGGED: info.state = EndpointState::Unplugged; break;
        }
    }

    // Open Property Store
    Microsoft::WRL::ComPtr<IPropertyStore> pProps;
    HRESULT hr = pDevice->OpenPropertyStore(STGM_READ, &pProps);
    if (SUCCEEDED(hr) && pProps) {
        PROPVARIANT pv;
        PropVariantInit(&pv);

        // Friendly Name
        if (SUCCEEDED(pProps->GetValue(Audio::PKEY_Device_FriendlyName_Key, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
            info.friendlyName = Audio::WideToUtf8(pv.pwszVal);
            PropVariantClear(&pv);
        }

        // Adapter / Interface Friendly Name
        if (SUCCEEDED(pProps->GetValue(Audio::PKEY_DeviceInterface_FriendlyName_Key, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
            info.adapterName = Audio::WideToUtf8(pv.pwszVal);
            PropVariantClear(&pv);
        }

        // Device Description
        if (SUCCEEDED(pProps->GetValue(Audio::PKEY_Device_DeviceDesc_Key, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
            info.description = Audio::WideToUtf8(pv.pwszVal);
            PropVariantClear(&pv);
        }

        // Form Factor
        if (SUCCEEDED(pProps->GetValue(Audio::PKEY_AudioEndpoint_FormFactor_Key, &pv)) && pv.vt == VT_UI4) {
            info.formFactor = static_cast<EndpointFormFactor>(pv.ulVal);
            PropVariantClear(&pv);
        }
    }

    // Fallback friendly name
    if (info.friendlyName.empty()) {
        info.friendlyName = info.description.empty() ? "Audio Endpoint" : info.description;
    }

    // Classify Device Type and Connection Type
    std::string lowerName = info.friendlyName;
    std::string lowerAdapter = info.adapterName;
    std::string lowerDesc = info.description;
    auto toLower = [](std::string& s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    };
    toLower(lowerName);
    toLower(lowerAdapter);
    toLower(lowerDesc);

    if (lowerName.find("bluetooth") != std::string::npos || 
        lowerAdapter.find("bluetooth") != std::string::npos ||
        lowerDesc.find("bluetooth") != std::string::npos ||
        lowerAdapter.find("bthenum") != std::string::npos ||
        lowerAdapter.find("hands-free") != std::string::npos) {
        info.isBluetooth = true;
        info.deviceType = DeviceType::Bluetooth;
    } else if (lowerName.find("usb") != std::string::npos || 
               lowerAdapter.find("usb") != std::string::npos ||
               lowerDesc.find("usb") != std::string::npos) {
        info.isUSB = true;
        info.deviceType = DeviceType::USBAudio;
    } else if (info.formFactor == DigitalAudioDisplayDevice || 
               lowerName.find("hdmi") != std::string::npos || 
               lowerName.find("displayport") != std::string::npos ||
               lowerName.find("tv") != std::string::npos ||
               lowerAdapter.find("nvidia") != std::string::npos ||
               lowerAdapter.find("amd") != std::string::npos ||
               lowerAdapter.find("intel(r) display") != std::string::npos) {
        info.deviceType = DeviceType::HDMI_DisplayPort;
    } else if (info.formFactor == Headphones || lowerName.find("headphone") != std::string::npos) {
        info.deviceType = DeviceType::Headphones;
    } else if (info.formFactor == Headset || lowerName.find("headset") != std::string::npos) {
        info.deviceType = DeviceType::Headset;
    } else if (info.formFactor == SPDIF || lowerName.find("spdif") != std::string::npos || lowerName.find("optical") != std::string::npos) {
        info.deviceType = DeviceType::SPDIF;
    } else if (lowerName.find("cable") != std::string::npos || lowerName.find("virtual") != std::string::npos || lowerName.find("voicemeeter") != std::string::npos) {
        info.deviceType = DeviceType::Virtual;
    } else {
        info.deviceType = DeviceType::Speakers;
    }

    // Inspect Native Mix Format via IAudioClient
    Microsoft::WRL::ComPtr<IAudioClient> pAudioClient;
    hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pAudioClient);
    if (SUCCEEDED(hr) && pAudioClient) {
        WAVEFORMATEX* pMixFormat = nullptr;
        if (SUCCEEDED(pAudioClient->GetMixFormat(&pMixFormat)) && pMixFormat) {
            info.nativeFormat = ParseWaveFormat(pMixFormat);
            CoTaskMemFree(pMixFormat);
        }

        REFERENCE_TIME defPeriod = 0, minPeriod = 0;
        if (SUCCEEDED(pAudioClient->GetDevicePeriod(&defPeriod, &minPeriod))) {
            info.defaultPeriodicity = defPeriod;
            info.minimumPeriodicity = minPeriod;
        }
    }

    return info;
}

WinMidiSetup::Audio::AudioFormat DeviceEnumerator::ParseWaveFormat(const WAVEFORMATEX* pwfx) {
    WinMidiSetup::Audio::AudioFormat format;
    if (!pwfx) return format;

    format.sampleRate = pwfx->nSamplesPerSec;
    format.channels = pwfx->nChannels;
    format.bitsPerSample = pwfx->wBitsPerSample;

    if (pwfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
        format.sampleFormat = WinMidiSetup::Audio::SampleFormat::Float32;
        format.channelMask = (pwfx->nChannels == 1) ? SPEAKER_FRONT_CENTER : (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT);
    } else if (pwfx->wFormatTag == WAVE_FORMAT_PCM) {
        if (pwfx->wBitsPerSample == 16) {
            format.sampleFormat = WinMidiSetup::Audio::SampleFormat::PcmInt16;
        } else if (pwfx->wBitsPerSample == 24) {
            format.sampleFormat = WinMidiSetup::Audio::SampleFormat::PcmInt24Packed;
        } else if (pwfx->wBitsPerSample == 32) {
            format.sampleFormat = WinMidiSetup::Audio::SampleFormat::PcmInt32;
        }
        format.channelMask = (pwfx->nChannels == 1) ? SPEAKER_FRONT_CENTER : (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT);
    } else if (pwfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto* pExt = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(pwfx);
        format.channelMask = pExt->dwChannelMask;
        if (IsEqualGUID(pExt->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)) {
            format.sampleFormat = WinMidiSetup::Audio::SampleFormat::Float32;
        } else if (IsEqualGUID(pExt->SubFormat, KSDATAFORMAT_SUBTYPE_PCM)) {
            if (pExt->Samples.wValidBitsPerSample == 24 && pwfx->wBitsPerSample == 32) {
                format.sampleFormat = WinMidiSetup::Audio::SampleFormat::PcmInt24In32;
            } else if (pExt->Samples.wValidBitsPerSample == 24 && pwfx->wBitsPerSample == 24) {
                format.sampleFormat = WinMidiSetup::Audio::SampleFormat::PcmInt24Packed;
            } else if (pExt->Samples.wValidBitsPerSample == 16 || pwfx->wBitsPerSample == 16) {
                format.sampleFormat = WinMidiSetup::Audio::SampleFormat::PcmInt16;
            } else if (pExt->Samples.wValidBitsPerSample == 32 || pwfx->wBitsPerSample == 32) {
                format.sampleFormat = WinMidiSetup::Audio::SampleFormat::PcmInt32;
            }
        }
    }

    return format;
}

} // namespace WinMidiSetup::Devices
