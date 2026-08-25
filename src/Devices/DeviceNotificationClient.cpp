#include "Devices/DeviceNotificationClient.h"
#include "Logging/Logger.h"

namespace WinMidiSetup::Devices {

DeviceNotificationClient::DeviceNotificationClient() = default;

STDMETHODIMP DeviceNotificationClient::QueryInterface(REFIID riid, void** ppvObject) {
    if (!ppvObject) return E_POINTER;
    if (riid == __uuidof(IUnknown)) {
        *ppvObject = static_cast<IUnknown*>(this);
    } else if (riid == __uuidof(IMMNotificationClient)) {
        *ppvObject = static_cast<IMMNotificationClient*>(this);
    } else {
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) DeviceNotificationClient::AddRef() {
    return ++m_refCount;
}

STDMETHODIMP_(ULONG) DeviceNotificationClient::Release() {
    ULONG count = --m_refCount;
    if (count == 0) {
        delete this;
    }
    return count;
}

STDMETHODIMP DeviceNotificationClient::OnDeviceStateChanged(LPCWSTR pwstrDeviceId, DWORD dwNewState) {
    std::wstring devId = pwstrDeviceId ? pwstrDeviceId : L"";
    std::string devIdUtf8 = Audio::WideToUtf8(devId);
    
    std::string stateStr = "Unknown";
    switch (dwNewState) {
        case DEVICE_STATE_ACTIVE: stateStr = "ACTIVE"; break;
        case DEVICE_STATE_DISABLED: stateStr = "DISABLED"; break;
        case DEVICE_STATE_NOTPRESENT: stateStr = "NOT PRESENT"; break;
        case DEVICE_STATE_UNPLUGGED: stateStr = "UNPLUGGED"; break;
    }
    LOG_INFO("Endpoint state changed: " << devIdUtf8 << " -> " << stateStr);

    if (m_onStateChanged) {
        m_onStateChanged(devId, dwNewState);
    }
    return S_OK;
}

STDMETHODIMP DeviceNotificationClient::OnDeviceAdded(LPCWSTR pwstrDeviceId) {
    std::wstring devId = pwstrDeviceId ? pwstrDeviceId : L"";
    std::string devIdUtf8 = Audio::WideToUtf8(devId);
    LOG_INFO("Endpoint added: " << devIdUtf8);

    if (m_onAdded) {
        m_onAdded(devId);
    }
    return S_OK;
}

STDMETHODIMP DeviceNotificationClient::OnDeviceRemoved(LPCWSTR pwstrDeviceId) {
    std::wstring devId = pwstrDeviceId ? pwstrDeviceId : L"";
    std::string devIdUtf8 = Audio::WideToUtf8(devId);
    LOG_INFO("Endpoint removed: " << devIdUtf8);

    if (m_onRemoved) {
        m_onRemoved(devId);
    }
    return S_OK;
}

STDMETHODIMP DeviceNotificationClient::OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR pwstrDefaultDeviceId) {
    std::wstring devId = pwstrDefaultDeviceId ? pwstrDefaultDeviceId : L"";
    std::string devIdUtf8 = Audio::WideToUtf8(devId);
    if (flow == eRender) {
        LOG_INFO("Default render device changed (Role=" << role << "): " << devIdUtf8);
    }

    if (m_onDefaultChanged) {
        m_onDefaultChanged(flow, role, devId);
    }
    return S_OK;
}

STDMETHODIMP DeviceNotificationClient::OnPropertyValueChanged(LPCWSTR pwstrDeviceId, const PROPERTYKEY key) {
    std::wstring devId = pwstrDeviceId ? pwstrDeviceId : L"";
    if (m_onPropChanged) {
        m_onPropChanged(devId, key);
    }
    return S_OK;
}

} // namespace WinMidiSetup::Devices
