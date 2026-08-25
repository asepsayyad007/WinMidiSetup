#include <windows.h>
#include <dsound.h>
#include <wrl/client.h>
#include <iostream>
#include <vector>
#include <cmath>
#include <io.h>
#include <fcntl.h>

#pragma comment(lib, "dsound.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "ole32.lib")

int main() {
    _setmode(_fileno(stdout), _O_U8TEXT);
    CoInitialize(nullptr);

    std::wcout << L"Testing DirectSound Audio Output on AirPods Pro...\n";

    GUID airpodsGuid{};
    bool found = false;

    DirectSoundEnumerateW([](LPGUID lpGuid, LPCWSTR lpcstrDescription, LPCWSTR lpcstrModule, LPVOID lpContext) -> BOOL {
        if (lpcstrDescription && wcsstr(lpcstrDescription, L"AirPods") != nullptr && lpGuid != nullptr) {
            auto* pTarget = reinterpret_cast<GUID*>(lpContext);
            *pTarget = *lpGuid;
            return FALSE; // Stop enumeration
        }
        return TRUE;
    }, &airpodsGuid);

    Microsoft::WRL::ComPtr<IDirectSound> pDS;
    HRESULT hr = DirectSoundCreate(&airpodsGuid, &pDS, nullptr);
    if (FAILED(hr)) {
        std::wcout << L"DirectSoundCreate failed: 0x" << std::hex << hr << L"\n";
        return 1;
    }

    hr = pDS->SetCooperativeLevel(GetDesktopWindow(), DSSCL_PRIORITY);
    if (FAILED(hr)) {
        std::wcout << L"SetCooperativeLevel failed: 0x" << std::hex << hr << L"\n";
        return 1;
    }

    // 48000 Hz, 16-bit, Stereo
    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = 48000;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 4;
    wfx.nAvgBytesPerSec = 48000 * 4;

    size_t sampleCount = 48000 * 3; // 3 seconds
    DWORD bufferBytes = static_cast<DWORD>(sampleCount * 4);

    DSBUFFERDESC dsbd{};
    dsbd.dwSize = sizeof(DSBUFFERDESC);
    dsbd.dwFlags = DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2;
    dsbd.dwBufferBytes = bufferBytes;
    dsbd.lpwfxFormat = &wfx;

    Microsoft::WRL::ComPtr<IDirectSoundBuffer> pDSB;
    hr = pDS->CreateSoundBuffer(&dsbd, &pDSB, nullptr);
    if (FAILED(hr)) {
        std::wcout << L"CreateSoundBuffer failed: 0x" << std::hex << hr << L"\n";
        return 1;
    }

    // Fill buffer with 440 Hz sine wave
    void* pAudio1 = nullptr;
    DWORD bytes1 = 0;
    hr = pDSB->Lock(0, bufferBytes, &pAudio1, &bytes1, nullptr, nullptr, 0);
    if (SUCCEEDED(hr) && pAudio1) {
        int16_t* pSamples = reinterpret_cast<int16_t*>(pAudio1);
        for (size_t i = 0; i < sampleCount; ++i) {
            double t = static_cast<double>(i) / 48000.0;
            int16_t sample = static_cast<int16_t>(sin(2.0 * 3.14159265358979 * 440.0 * t) * 16000.0);
            pSamples[i * 2 + 0] = sample;
            pSamples[i * 2 + 1] = sample;
        }
        pDSB->Unlock(pAudio1, bytes1, nullptr, 0);
    }

    std::wcout << L"Playing 3 seconds 440Hz test tone through AirPods Pro via DirectSound...\n";
    pDSB->SetCurrentPosition(0);
    hr = pDSB->Play(0, 0, 0);
    if (SUCCEEDED(hr)) {
        std::wcout << L"DirectSound Play called successfully! Listening...\n";
        Sleep(3500);
        pDSB->Stop();
        std::wcout << L"Playback finished!\n";
    } else {
        std::wcout << L"DirectSound Play failed: 0x" << std::hex << hr << L"\n";
    }

    CoUninitialize();
    return 0;
}
