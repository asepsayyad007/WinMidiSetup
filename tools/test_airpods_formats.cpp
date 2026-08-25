#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <iostream>
#include <string>
#include <io.h>
#include <fcntl.h>

int main() {
    _setmode(_fileno(stdout), _O_U8TEXT);
    CoInitialize(nullptr);

    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> pEnumerator;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);

    Microsoft::WRL::ComPtr<IMMDeviceCollection> pCol;
    pEnumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &pCol);

    UINT count = 0;
    pCol->GetCount(&count);

    std::wcout << L"Active Playback Endpoints (" << count << L"):\n\n";

    for (int i = static_cast<int>(count) - 1; i >= 0; --i) {
        Microsoft::WRL::ComPtr<IMMDevice> pDev;
        pCol->Item(i, &pDev);

        LPWSTR pId = nullptr;
        pDev->GetId(&pId);

        Microsoft::WRL::ComPtr<IPropertyStore> pProps;
        pDev->OpenPropertyStore(STGM_READ, &pProps);

        PROPVARIANT var;
        PropVariantInit(&var);
        pProps->GetValue(PKEY_Device_FriendlyName, &var);

        std::wstring name = (var.vt == VT_LPWSTR ? var.pwszVal : L"Unknown");
        std::wcout << L"[" << i << L"] " << name << L"\n";
        std::wcout << L"    ID: " << (pId ? pId : L"") << L"\n";

        Microsoft::WRL::ComPtr<IAudioClient> pClient;
        HRESULT hr = pDev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pClient);
        if (FAILED(hr)) {
            std::wcout << L"    -> Activate failed: 0x" << std::hex << hr << std::dec << L"\n";
        } else {
            WAVEFORMATEX* pWfx = nullptr;
            hr = pClient->GetMixFormat(&pWfx);
            if (SUCCEEDED(hr) && pWfx) {
                std::wcout << L"    MixFormat: " << pWfx->nSamplesPerSec << L" Hz, " 
                           << pWfx->nChannels << L" ch, " << pWfx->wBitsPerSample << L"-bit, tag=" << pWfx->wFormatTag << L"\n";

                // Test 1: Shared with MixFormat
                hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 100000, 0, pWfx, nullptr);
                std::wcout << L"    Shared Mode (10ms): " << (SUCCEEDED(hr) ? L"SUCCESS" : L"FAILED (0x" + std::to_wstring(hr) + L")") << L"\n";

                if (FAILED(hr)) {
                    // Test 2: Shared with AutoConvert
                    pClient.Reset();
                    pDev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pClient);
                    DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
                    hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 0, 0, pWfx, nullptr);
                    std::wcout << L"    Shared AutoConvert (0ms): " << (SUCCEEDED(hr) ? L"SUCCESS" : L"FAILED (0x" + std::to_wstring(hr) + L")") << L"\n";
                }

                if (FAILED(hr)) {
                    // Test 3: Exclusive Mode Test (to see if shared audio engine is locked)
                    pClient.Reset();
                    pDev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pClient);
                    hr = pClient->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE, 0, 500000, 500000, pWfx, nullptr);
                    std::wcout << L"    Exclusive Mode: " << (SUCCEEDED(hr) ? L"SUCCESS" : L"FAILED (0x" + std::to_wstring(hr) + L")") << L"\n";
                }

                CoTaskMemFree(pWfx);
            }
        }

        PropVariantClear(&var);
        if (pId) CoTaskMemFree(pId);
        std::wcout << L"\n";
    }

    CoUninitialize();
    return 0;
}
