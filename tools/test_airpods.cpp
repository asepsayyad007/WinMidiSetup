#include "Audio/AudioCommon.h"
#include "Audio/WASAPIRenderer.h"
#include "Audio/AudioRouter.h"
#include "Audio/TestToneSource.h"
#include "Devices/DeviceEnumerator.h"
#include "Logging/Logger.h"
#include <iostream>
#include <iomanip>
#include <endpointvolume.h>

int main() {
    using namespace WinMidiSetup;
    using namespace WinMidiSetup::Audio;
    using namespace WinMidiSetup::Devices;

    ScopedCoInitialize comInit(COINIT_MULTITHREADED);
    std::cout << "======================================================================\n";
    std::cout << "  Multi-Device Audio Output Test (PC Speaker + 2 Bluetooth Headphones)\n";
    std::cout << "======================================================================\n\n";

    DeviceEnumerator enumerator;
    enumerator.Initialize();
    auto devices = enumerator.EnumeratePlaybackDevices();

    std::cout << "Discovered " << devices.size() << " active playback endpoints:\n";
    for (size_t i = 0; i < devices.size(); ++i) {
        std::cout << " [" << i << "] " << devices[i].friendlyName 
                  << " (" << devices[i].GetDeviceTypeString() << ")\n"
                  << "     ID: " << devices[i].idUtf8 << "\n"
                  << "     Format: " << devices[i].nativeFormat.ToString() << "\n";
    }
    std::cout << "\n----------------------------------------------------------------------\n";

    // Setup Test Tone Source: 440 Hz Sine Wave
    AudioFormat internalFmt;
    internalFmt.sampleRate = 48000;
    internalFmt.channels = 2;
    internalFmt.sampleFormat = SampleFormat::Float32;

    auto toneSource = std::make_shared<TestToneSource>();
    toneSource->Initialize(internalFmt);
    toneSource->SetToneMode(ToneMode::SineWave);
    toneSource->SetFrequency(440.0f); // 440 Hz Concert A
    toneSource->SetAmplitude(0.5f);

    AudioRouter router;
    router.SetAudioSource(toneSource);

    std::cout << "Adding and initializing all audio playback devices...\n";
    for (const auto& dev : devices) {
        std::cout << "\n-> Connecting to: " << dev.friendlyName << " ...\n";

        // Check hardware volume and mute state
        Microsoft::WRL::ComPtr<IMMDevice> pDev;
        if (SUCCEEDED(enumerator.GetIMMDevice(dev.id, pDev))) {
            Microsoft::WRL::ComPtr<IAudioEndpointVolume> pEpVol;
            if (SUCCEEDED(pDev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, &pEpVol))) {
                BOOL isMuted = FALSE;
                float volLevel = 0.0f;
                pEpVol->GetMute(&isMuted);
                pEpVol->GetMasterVolumeLevelScalar(&volLevel);
                std::cout << "   [Endpoint Volume]: " << static_cast<int>(volLevel * 100) << "%, Muted: " << (isMuted ? "YES" : "NO") << "\n";
                if (isMuted) {
                    std::cout << "   [Action]: Unmuting device hardware endpoint...\n";
                    pEpVol->SetMute(FALSE, nullptr);
                }
                if (volLevel < 0.2f) {
                    std::cout << "   [Action]: Raising endpoint hardware volume to 70%...\n";
                    pEpVol->SetMasterVolumeLevelScalar(0.70f, nullptr);
                }
            }
        }

        bool added = router.AddOutputDevice(dev);
        std::cout << "   Router status: " << (added ? "READY" : "FAILED") << "\n";
    }

    std::cout << "\n----------------------------------------------------------------------\n";
    std::cout << "▶ STARTING SIMULTANEOUS AUDIO PLAYBACK TO ALL DEVICES (10 SECONDS)...\n";
    std::cout << "----------------------------------------------------------------------\n";

    if (!router.Start()) {
        std::cerr << "[ERROR] Failed to start audio router.\n";
        return 1;
    }

    for (int sec = 1; sec <= 10; ++sec) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        auto stats = router.GetStats();

        std::cout << "[" << std::setw(2) << sec << "s] Master Peak: " 
                  << std::fixed << std::setprecision(2) << stats.masterPeakLeft << " | Meter: "
                  << std::string(static_cast<size_t>(stats.masterPeakLeft * 20), '=') << "\n";

        for (const auto& ch : stats.channelStats) {
            std::cout << "   * " << std::left << std::setw(32) << ch.friendlyName.substr(0, 30)
                      << " | State: " << (ch.rendererState == RendererState::Running ? "RUNNING (AUDIO OUT)" : (ch.rendererState == RendererState::Recovering ? "RECONNECTING" : "STOPPED"))
                      << " | Vol: " << static_cast<int>(ch.volume * 100) << "%"
                      << " | Underruns: " << ch.underrunCount 
                      << " | Latency: " << ch.estimatedLatencyMs << "ms\n";
        }
    }

    std::cout << "\nStopping audio playback...\n";
    router.Stop();
    enumerator.Shutdown();

    std::cout << "======================================================================\n";
    std::cout << "Audio test completed.\n";
    std::cout << "======================================================================\n";
    return 0;
}
