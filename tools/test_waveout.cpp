#include <windows.h>
#include <mmsystem.h>
#include <iostream>
#include <vector>
#include <cmath>
#pragma comment(lib, "winmm.lib")

int main() {
    int devId = 3; // Headphones (Asep's AirPods Pro)
    std::cout << "Testing waveOutOpen on Device " << devId << "...\n";

    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = 44100;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    HWAVEOUT hWaveOut = nullptr;
    MMRESULT res = waveOutOpen(&hWaveOut, devId, &wfx, 0, 0, CALLBACK_NULL);
    if (res != MMSYSERR_NOERROR) {
        std::cout << "waveOutOpen 44100Hz failed with error: " << res << "\n";
        wfx.nSamplesPerSec = 48000;
        wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
        res = waveOutOpen(&hWaveOut, devId, &wfx, 0, 0, CALLBACK_NULL);
        if (res != MMSYSERR_NOERROR) {
            std::cout << "waveOutOpen 48000Hz failed with error: " << res << "\n";
            return 1;
        }
    }

    std::cout << "waveOutOpen SUCCEEDED on AirPods Pro at " << wfx.nSamplesPerSec << " Hz!\n";

    // Generate 2 seconds of 440Hz tone
    size_t sampleCount = wfx.nSamplesPerSec * 2;
    std::vector<int16_t> audioData(sampleCount * 2);
    for (size_t i = 0; i < sampleCount; ++i) {
        double t = static_cast<double>(i) / wfx.nSamplesPerSec;
        int16_t sample = static_cast<int16_t>(sin(2.0 * 3.14159265358979 * 440.0 * t) * 16000.0);
        audioData[i * 2 + 0] = sample;
        audioData[i * 2 + 1] = sample;
    }

    WAVEHDR hdr{};
    hdr.lpData = reinterpret_cast<LPSTR>(audioData.data());
    hdr.dwBufferLength = static_cast<DWORD>(audioData.size() * sizeof(int16_t));

    waveOutPrepareHeader(hWaveOut, &hdr, sizeof(WAVEHDR));
    waveOutWrite(hWaveOut, &hdr, sizeof(WAVEHDR));

    std::cout << "Playing 2 seconds of audio through AirPods Pro...\n";
    Sleep(2200);

    waveOutUnprepareHeader(hWaveOut, &hdr, sizeof(WAVEHDR));
    waveOutClose(hWaveOut);
    std::cout << "Playback completed successfully!\n";
    return 0;
}
