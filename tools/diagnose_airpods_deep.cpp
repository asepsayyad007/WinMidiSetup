#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <iostream>
#include <vector>
#include <string>
#include <io.h>
#include <fcntl.h>

void TestFormat(IAudioClient* pClient, const std::wstring& desc, WAVEFORMATEX* pWfx, DWORD flags, REFERENCE_TIME duration) {
    HRESULT hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, duration, 0, pWfx, nullptr);
    std::wcout << L"  - " << desc << L": " << (SUCCEEDED(hr) ? L"SUCCESS!" : L"FAILED (0x" + std::to_wstring(hr) + L")") << L"\n";
}

int main() {
    _setmode(_fileno(stdout), _O_U8TEXT);
    CoInitialize(nullptr);

    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> pEnumerator;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);

    Microsoft::WRL::ComPtr<IMMDeviceCollection> pCol;
    pEnumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &pCol);

    UINT count = 0;
    pCol->GetCount(&count);

    for (UINT i = 0; i < count; ++i) {
        Microsoft::WRL::ComPtr<IMMDevice> pDev;
        pCol->Item(i, &pDev);

        Microsoft::WRL::ComPtr<IPropertyStore> pProps;
        pDev->OpenPropertyStore(STGM_READ, &pProps);

        PROPVARIANT var;
        PropVariantInit(&var);
        pProps->GetValue(PKEY_Device_FriendlyName, &var);
        std::wstring name = (var.vt == VT_LPWSTR ? var.pwszVal : L"Unknown");
        PropVariantClear(&var);

        if (name.find(L"AirPods") == std::wstring::npos) continue;

        std::wcout << L"Testing Deep Diagnostics on: " << name << L"\n";

        // Try AudioCategory_Media
        {
            Microsoft::WRL::ComPtr<IAudioClient2> pClient2;
            HRESULT hr = pDev->Activate(__uuidof(IAudioClient2), CLSCTX_ALL, nullptr, &pClient2);
            if (SUCCEEDED(hr) && pClient2) {
                AudioClientProperties clientProps{};
                clientProps.cbSize = sizeof(AudioClientProperties);
                clientProps.bIsOffload = FALSE;
                clientProps.eCategory = AudioCategory_Media;
                pClient2->SetClientProperties(&clientProps);

                WAVEFORMATEX* pMix = nullptr;
                pClient2->GetMixFormat(&pMix);
                if (pMix) {
                    TestFormat(pClient2.Get(), L"Category Media + MixFormat (100ms)", pMix, 0, 1000000);
                    CoTaskMemFree(pMix);
                }
            }
        }

        // Try AudioCategory_Communications
        {
            Microsoft::WRL::ComPtr<IAudioClient2> pClient2;
            HRESULT hr = pDev->Activate(__uuidof(IAudioClient2), CLSCTX_ALL, nullptr, &pClient2);
            if (SUCCEEDED(hr) && pClient2) {
                AudioClientProperties clientProps{};
                clientProps.cbSize = sizeof(AudioClientProperties);
                clientProps.bIsOffload = FALSE;
                clientProps.eCategory = AudioCategory_Communications;
                pClient2->SetClientProperties(&clientProps);

                WAVEFORMATEX* pMix = nullptr;
                pClient2->GetMixFormat(&pMix);
                if (pMix) {
                    TestFormat(pClient2.Get(), L"Category Comm + MixFormat (100ms)", pMix, 0, 1000000);
                    CoTaskMemFree(pMix);
                }
            }
        }

        // Try AudioCategory_GameMedia with AutoConvert
        {
            Microsoft::WRL::ComPtr<IAudioClient2> pClient2;
            HRESULT hr = pDev->Activate(__uuidof(IAudioClient2), CLSCTX_ALL, nullptr, &pClient2);
            if (SUCCEEDED(hr) && pClient2) {
                AudioClientProperties clientProps{};
                clientProps.cbSize = sizeof(AudioClientProperties);
                clientProps.bIsOffload = FALSE;
                clientProps.eCategory = AudioCategory_GameMedia;
                pClient2->SetClientProperties(&clientProps);

                WAVEFORMATEX* pMix = nullptr;
                pClient2->GetMixFormat(&pMix);
                if (pMix) {
                    DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
                    TestFormat(pClient2.Get(), L"Category GameMedia + AutoConvert", pMix, flags, 0);
                    CoTaskMemFree(pMix);
                }
            }
        }

        // Try DirectSound
        std::wcout << L"\n";
    }

    CoUninitialize();
    return 0;
}
