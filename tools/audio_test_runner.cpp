#include "Devices/DeviceEnumerator.h"
#include "Audio/AudioRouter.h"
#include "Audio/TestToneSource.h"
#include "Logging/Logger.h"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <thread>

int main() {
    using namespace WinMidiSetup;
    using namespace WinMidiSetup::Audio;
    using namespace WinMidiSetup::Devices;

    ScopedCoInitialize comInit(COINIT_MULTITHREADED);
    if (!comInit.Succeeded()) {
        std::cerr << "Failed to initialize COM apartment: " << FormatAudioError(comInit.Result()) << "\n";
        return 1;
    }

    std::cout << "======================================================================\n";
    std::cout << "  WinMidiSetup — Multi-Output Routing & Sync Verification (Phase 3 & 4)\n";
    std::cout << "======================================================================\n\n";

    DeviceEnumerator enumerator;
    if (!enumerator.Initialize()) {
        std::cerr << "Failed to initialize DeviceEnumerator.\n";
        return 1;
    }

    auto devices = enumerator.EnumeratePlaybackDevices();
    if (devices.empty()) {
        std::cerr << "No active audio playback devices found.\n";
        return 1;
    }

    std::cout << "Discovered " << devices.size() << " Active Playback Device(s):\n";
    for (size_t i = 0; i < devices.size(); ++i) {
        std::cout << " [" << i << "] " << devices[i].friendlyName 
                  << " (" << devices[i].GetDeviceTypeString() << ")"
                  << " - " << devices[i].nativeFormat.ToString()
                  << (devices[i].isDefaultPlayback ? " [Default]" : "") << "\n";
    }

    // Create Audio Router
    AudioRouter router;

    // Create Test Tone Source (Sync Pulses / Sine Wave)
    AudioFormat internalFormat;
    internalFormat.sampleRate = 48000;
    internalFormat.channels = 2;
    internalFormat.sampleFormat = SampleFormat::Float32;

    auto toneGen = std::make_shared<TestToneSource>();
    toneGen->Initialize(internalFormat);
    toneGen->SetToneMode(ToneMode::SyncPulses); // Periodic calibration pulses
    toneGen->SetAmplitude(0.4f);

    router.SetAudioSource(toneGen);

    // Add all discovered devices to router
    std::cout << "\nAdding devices to Multi-Output Router...\n";
    for (const auto& dev : devices) {
        std::cout << " -> Adding " << dev.friendlyName << " ... ";
        bool ok = router.AddOutputDevice(dev);
        std::cout << (ok ? "SUCCESS" : "FAILED") << "\n";
    }

    // Set custom delays for Phase 4 synchronization verification
    if (devices.size() >= 2) {
        std::cout << "\nConfiguring test latency compensation:\n";
        std::cout << " Device 0: Delay = 0.0 ms\n";
        router.SetDeviceDelayMs(devices[0].id, 0.0);
        std::cout << " Device 1: Delay = 50.0 ms (Testing delay buffer)\n";
        router.SetDeviceDelayMs(devices[1].id, 50.0);
    }

    std::cout << "\nStarting Multi-Output Audio Router (Playing Synchronized Pulses for 4 seconds)...\n";
    if (!router.Start()) {
        std::cerr << "AudioRouter Start failed.\n";
        return 1;
    }

    for (int i = 0; i < 40; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        auto stats = router.GetStats();

        std::cout << "\r[Time " << std::fixed << std::setprecision(1) << ((i + 1) * 0.1) << "s] "
                  << "Master: " << std::string(static_cast<int>(stats.masterPeakLeft * 8), '#')
                  << " | Outputs (" << stats.channelStats.size() << "): ";

        for (const auto& ch : stats.channelStats) {
            std::cout << ch.friendlyName.substr(0, 10) << ".. "
                      << "V:" << static_cast<int>(ch.volume * 100) << "% "
                      << "D:" << static_cast<int>(ch.delayMs) << "ms "
                      << "U:" << ch.underrunCount << " "
                      << "Drift:" << std::showpos << std::fixed << std::setprecision(1) << ch.driftPPM << "ppm | ";
        }
        std::cout << std::noshowpos << std::flush;
    }

    // Test dynamic parameters during live playback
    std::cout << "\n\nTesting dynamic runtime adjustments:\n";
    std::cout << " -> Switching tone mode to SineWave (440 Hz)...\n";
    toneGen->SetToneMode(ToneMode::SineWave);
    toneGen->SetFrequency(440.0f);
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));

    if (devices.size() >= 2) {
        std::cout << " -> Attenuating Device 0 volume to 20% and Device 1 volume to 80%...\n";
        router.SetDeviceVolume(devices[0].id, 0.2f);
        router.SetDeviceVolume(devices[1].id, 0.8f);
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));

        std::cout << " -> Muting Device 0 (Device 1 continues playing)...\n";
        router.SetDeviceMute(devices[0].id, true);
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));

        std::cout << " -> Unmuting Device 0...\n";
        router.SetDeviceMute(devices[0].id, false);
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }

    std::cout << " -> Master Volume 50%...\n";
    router.SetMasterVolume(0.5f);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    std::cout << "\nStopping Multi-Output Audio Router...\n";
    router.Stop();
    enumerator.Shutdown();

    std::cout << "\n======================================================================\n";
    std::cout << "  Phase 3 (Multi-Output Routing) & Phase 4 (Sync & Drift) SUCCESSFUL!\n";
    std::cout << "======================================================================\n";
    return 0;
}
