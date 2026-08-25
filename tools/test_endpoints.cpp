#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <iostream>

int main() {
    CoInitialize(nullptr);

    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> pEnumerator;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);

    Microsoft::WRL::ComPtr<IMMDeviceCollection> pCol;
    pEnumerator->EnumAudioEndpoints(eRender, DEVICE_STATEMASK_ALL, &pCol);

    UINT count = 0;
    pCol->GetCount(&count);

    std::cout << "Found " << count << " total audio render endpoints:\n";
    for (UINT i = 0; i < count; ++i) {
        Microsoft::WRL::ComPtr<IMMDevice> pDev;
        pCol->Item(i, &pDev);

        DWORD state = 0;
        pDev->GetState(&state);

        LPWSTR pId = nullptr;
        pDev->GetId(&pId);

        Microsoft::WRL::ComPtr<IPropertyStore> pProps;
        pDev->OpenPropertyStore(STGM_READ, &pProps);

        PROPVARIANT var;
        PropVariantInit(&var);
        pProps->GetValue(PKEY_Device_FriendlyName, &var);

        std::wcout << L"[" << i << L"] " << (var.vt == VT_LPWSTR ? var.pwszVal : L"Unknown")
                   << L" | State: " << (state == DEVICE_STATE_ACTIVE ? L"ACTIVE" : (state == DEVICE_STATE_DISABLED ? L"DISABLED" : (state == DEVICE_STATE_NOTPRESENT ? L"NOTPRESENT" : L"UNPLUGGED")))
                   << L" | ID: " << (pId ? pId : L"") << L"\n";

        if (state == DEVICE_STATE_ACTIVE) {
            Microsoft::WRL::ComPtr<IAudioClient> pClient;
            HRESULT hr = pDev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pClient);
            if (SUCCEEDED(hr)) {
                WAVEFORMATEX* pWfx = nullptr;
                hr = pClient->GetMixFormat(&pWfx);
                if (SUCCEEDED(hr) && pWfx) {
                    hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 100000, 0, pWfx, nullptr);
                    if (SUCCEEDED(hr)) {
                        std::wcout << L"     -> WASAPI Shared Init: OK\n";
                    } else {
                        std::wcout << L"     -> WASAPI Shared Init: FAILED (0x" << std::hex << hr << std::dec << L")\n";
                    }
                    CoTaskMemFree(pWfx);
                }
            } else {
                std::wcout << L"     -> Activate failed: 0x" << std::hex << hr << std::dec << L"\n";
            }
        }

        PropVariantClear(&var);
        if (pId) CoTaskMemFree(pId);
    }

    CoUninitialize();
    return 0;
}
