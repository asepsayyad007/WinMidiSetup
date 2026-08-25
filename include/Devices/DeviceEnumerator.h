#pragma once

#include "Devices/AudioDeviceInfo.h"
#include "Devices/DeviceNotificationClient.h"
#include <vector>
#include <memory>
#include <mutex>
#include <functional>
#include <optional>

namespace WinMidiSetup::Devices {

class DeviceEnumerator {
public:
    using DeviceListChangedCallback = std::function<void(const std::vector<AudioDeviceInfo>&)>;

    DeviceEnumerator();
    ~DeviceEnumerator();

    // Initialize COM and setup notifications
    bool Initialize();
    void Shutdown();

    // Re-enumerate all active playback endpoints
    std::vector<AudioDeviceInfo> EnumeratePlaybackDevices();

    // Get currently cached device list (thread-safe)
    std::vector<AudioDeviceInfo> GetCachedDevices() const;

    // Find specific device by ID or name
    std::optional<AudioDeviceInfo> FindDeviceById(const std::wstring& id) const;
    std::optional<AudioDeviceInfo> FindDeviceByName(const std::string& friendlyName) const;
    std::optional<AudioDeviceInfo> GetDefaultPlaybackDevice() const;

    // Open IMMDevice for a given endpoint ID
    HRESULT GetIMMDevice(const std::wstring& id, Microsoft::WRL::ComPtr<IMMDevice>& outDevice) const;
    HRESULT GetDefaultIMMDevice(Microsoft::WRL::ComPtr<IMMDevice>& outDevice) const;

    // Subscribe to device list changes (hotplug, removal, default change)
    void SetOnDeviceListChanged(DeviceListChangedCallback callback) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_listChangedCallback = callback;
    }

private:
    void SetupNotificationHandlers();
    AudioDeviceInfo ParseDeviceInfo(Microsoft::WRL::ComPtr<IMMDevice> pDevice, 
                                   const std::wstring& defaultPlaybackId, 
                                   const std::wstring& defaultCommId);
    static WinMidiSetup::Audio::AudioFormat ParseWaveFormat(const WAVEFORMATEX* pwfx);

    mutable std::mutex m_mutex;
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> m_pEnumerator;
    Microsoft::WRL::ComPtr<DeviceNotificationClient> m_pNotificationClient;
    std::vector<AudioDeviceInfo> m_cachedDevices;
    DeviceListChangedCallback m_listChangedCallback;
    bool m_initialized = false;
};

} // namespace WinMidiSetup::Devices
