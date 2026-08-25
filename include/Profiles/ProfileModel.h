#pragma once

#include <string>
#include <vector>

namespace WinMidiSetup::Profiles {

struct DeviceProfileConfig {
    std::wstring deviceId;
    std::string friendlyName;
    bool enabled = true;
    float volume = 1.0f;
    bool muted = false;
    double delayMs = 0.0;
};

struct AudioProfile {
    std::string name;
    float masterVolume = 1.0f;
    bool masterMuted = false;
    std::vector<DeviceProfileConfig> devices;
};

struct AppSettings {
    bool startWithWindows = false;
    bool startMinimized = false;
    bool minimizeToTray = true;
    bool autoActivateLastProfile = true;
    std::string lastActiveProfile = "Default";
    std::string defaultSourceType = "WASAPILoopback";
};

} // namespace WinMidiSetup::Profiles
