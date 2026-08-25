#pragma once

#include "Audio/AudioCommon.h"
#include <functional>
#include <string>
#include <atomic>

namespace WinMidiSetup::Devices {

class DeviceNotificationClient : public IMMNotificationClient {
public:
    using DeviceStateChangedCallback = std::function<void(const std::wstring& deviceId, DWORD newState)>;
    using DeviceAddedCallback = std::function<void(const std::wstring& deviceId)>;
    using DeviceRemovedCallback = std::function<void(const std::wstring& deviceId)>;
    using DefaultDeviceChangedCallback = std::function<void(EDataFlow flow, ERole role, const std::wstring& defaultDeviceId)>;
    using PropertyValueChangedCallback = std::function<void(const std::wstring& deviceId, const PROPERTYKEY key)>;

    DeviceNotificationClient();
    virtual ~DeviceNotificationClient() = default;

    // IUnknown methods
    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObject) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // IMMNotificationClient methods
    STDMETHODIMP OnDeviceStateChanged(LPCWSTR pwstrDeviceId, DWORD dwNewState) override;
    STDMETHODIMP OnDeviceAdded(LPCWSTR pwstrDeviceId) override;
    STDMETHODIMP OnDeviceRemoved(LPCWSTR pwstrDeviceId) override;
    STDMETHODIMP OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR pwstrDefaultDeviceId) override;
    STDMETHODIMP OnPropertyValueChanged(LPCWSTR pwstrDeviceId, const PROPERTYKEY key) override;

    // Callback setters
    void SetOnDeviceStateChanged(DeviceStateChangedCallback cb) { m_onStateChanged = cb; }
    void SetOnDeviceAdded(DeviceAddedCallback cb) { m_onAdded = cb; }
    void SetOnDeviceRemoved(DeviceRemovedCallback cb) { m_onRemoved = cb; }
    void SetOnDefaultDeviceChanged(DefaultDeviceChangedCallback cb) { m_onDefaultChanged = cb; }
    void SetOnPropertyValueChanged(PropertyValueChangedCallback cb) { m_onPropChanged = cb; }

private:
    std::atomic<ULONG> m_refCount{1};

    DeviceStateChangedCallback m_onStateChanged;
    DeviceAddedCallback m_onAdded;
    DeviceRemovedCallback m_onRemoved;
    DefaultDeviceChangedCallback m_onDefaultChanged;
    PropertyValueChangedCallback m_onPropChanged;
};

} // namespace WinMidiSetup::Devices
