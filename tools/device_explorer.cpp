#include "Devices/DeviceEnumerator.h"
#include "Logging/Logger.h"
#include <iostream>
#include <iomanip>

int main() {
    using namespace WinMidiSetup::Audio;
    using namespace WinMidiSetup::Devices;

    ScopedCoInitialize comInit(COINIT_MULTITHREADED);
    DeviceEnumerator enumerator;
    enumerator.Initialize();

    auto devices = enumerator.EnumeratePlaybackDevices();
    std::cout << "Inspecting " << devices.size() << " devices in detail:\n\n";

    for (const auto& dev : devices) {
        std::cout << "======================================================================\n";
        std::cout << " Device: " << dev.friendlyName << "\n";
        std::cout << " ID: " << dev.idUtf8 << "\n";
        std::cout << " Type: " << dev.GetDeviceTypeString() << "\n";
        std::cout << " Native Format: " << dev.nativeFormat.ToString() << "\n";

        Microsoft::WRL::ComPtr<IMMDevice> pDevice;
        HRESULT hr = enumerator.GetIMMDevice(dev.id, pDevice);
        if (FAILED(hr)) {
            std::cout << " -> GetIMMDevice failed: " << FormatAudioError(hr) << "\n";
            continue;
        }

        Microsoft::WRL::ComPtr<IAudioClient> pAudioClient;
        hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pAudioClient);
        if (FAILED(hr)) {
            std::cout << " -> Activate IAudioClient failed: " << FormatAudioError(hr) << "\n";
            continue;
        }

        WAVEFORMATEX* pMix = nullptr;
        hr = pAudioClient->GetMixFormat(&pMix);
        if (FAILED(hr) || !pMix) {
            std::cout << " -> GetMixFormat failed: " << FormatAudioError(hr) << "\n";
            continue;
        }

        std::cout << " Raw MixFormat:\n";
        std::cout << "   wFormatTag: " << pMix->wFormatTag 
                  << " (PCM=" << (pMix->wFormatTag == WAVE_FORMAT_PCM) 
                  << ", Float=" << (pMix->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) 
                  << ", Ext=" << (pMix->wFormatTag == WAVE_FORMAT_EXTENSIBLE) << ")\n";
        std::cout << "   nChannels: " << pMix->nChannels << "\n";
        std::cout << "   nSamplesPerSec: " << pMix->nSamplesPerSec << "\n";
        std::cout << "   wBitsPerSample: " << pMix->wBitsPerSample << "\n";
        std::cout << "   nBlockAlign: " << pMix->nBlockAlign << "\n";
        std::cout << "   cbSize: " << pMix->cbSize << "\n";

        WAVEFORMATEX* pClosest = nullptr;
        hr = pAudioClient->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED, pMix, &pClosest);
        std::cout << " IsFormatSupported (MixFormat): " << (hr == S_OK ? "S_OK (Supported)" : (hr == S_FALSE ? "S_FALSE (Closest match provided)" : FormatAudioError(hr))) << "\n";

        REFERENCE_TIME defP = 0, minP = 0;
        pAudioClient->GetDevicePeriod(&defP, &minP);
        std::cout << " Device Periods: Default=" << (defP / 10000.0) << "ms, Min=" << (minP / 10000.0) << "ms\n";

        // Try Initialize test 1: Event-driven + default period
        hr = pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_NOPERSIST, defP, 0, pMix, nullptr);
        std::cout << " Init Test 1 (Event + defPeriod): " << (SUCCEEDED(hr) ? "SUCCESS" : FormatAudioError(hr)) << "\n";

        if (FAILED(hr)) {
            // Re-activate for clean retry
            pAudioClient.Reset();
            pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pAudioClient);
            // Try Initialize test 2: Timer-driven + defPeriod
            hr = pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, defP, 0, pMix, nullptr);
            std::cout << " Init Test 2 (Timer + defPeriod): " << (SUCCEEDED(hr) ? "SUCCESS" : FormatAudioError(hr)) << "\n";
        }

        if (FAILED(hr)) {
            pAudioClient.Reset();
            pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pAudioClient);
            // Try Initialize test 3: Timer-driven + 0
            hr = pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 0, 0, pMix, nullptr);
            std::cout << " Init Test 3 (Timer + 0): " << (SUCCEEDED(hr) ? "SUCCESS" : FormatAudioError(hr)) << "\n";
        }

        if (FAILED(hr)) {
            pAudioClient.Reset();
            pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pAudioClient);
            // Try Initialize test 4: AutoConvert + defPeriod
            DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
            hr = pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, defP, 0, pMix, nullptr);
            std::cout << " Init Test 4 (AutoConvert + defPeriod): " << (SUCCEEDED(hr) ? "SUCCESS" : FormatAudioError(hr)) << "\n";
        }

        if (FAILED(hr)) {
            // Try Standard 16-bit PCM Stereo (44.1kHz or 48kHz)
            WAVEFORMATEX pcm16{};
            pcm16.wFormatTag = WAVE_FORMAT_PCM;
            pcm16.nChannels = 2;
            pcm16.nSamplesPerSec = pMix->nSamplesPerSec;
            pcm16.wBitsPerSample = 16;
            pcm16.nBlockAlign = 4;
            pcm16.nAvgBytesPerSec = pcm16.nSamplesPerSec * 4;
            pcm16.cbSize = 0;

            pAudioClient.Reset();
            pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &pAudioClient);
            hr = pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 0, 0, &pcm16, nullptr);
            std::cout << " Init Test 5 (PCM 16-bit + 0): " << (SUCCEEDED(hr) ? "SUCCESS" : FormatAudioError(hr)) << "\n";
        }

        if (pMix) CoTaskMemFree(pMix);
        if (pClosest) CoTaskMemFree(pClosest);
    }

    return 0;
}
