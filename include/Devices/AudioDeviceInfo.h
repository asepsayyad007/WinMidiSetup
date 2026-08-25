#pragma once

#include "Audio/AudioCommon.h"
#include <string>
#include <vector>

namespace WinMidiSetup::Devices {

enum class DeviceType {
    Unknown,
    Speakers,
    Headphones,
    Headset,
    HDMI_DisplayPort,
    Bluetooth,
    USBAudio,
    SPDIF,
    Virtual
};

enum class EndpointState {
    Active,
    Disabled,
    NotPresent,
    Unplugged
};

struct AudioDeviceInfo {
    std::wstring id;                      // Immutable endpoint ID string (IMMDevice ID)
    std::string idUtf8;                  // UTF-8 representation
    std::string friendlyName;            // "LG OLED TV", "Sony WH-1000XM4"
    std::string adapterName;             // "Realtek(R) Audio", "NVIDIA High Definition Audio"
    std::string description;             // Endpoint description
    DeviceType deviceType = DeviceType::Unknown;
    EndpointFormFactor formFactor = UnknownFormFactor;
    EndpointState state = EndpointState::Active;
    bool isDefaultPlayback = false;
    bool isDefaultCommunication = false;
    bool isBluetooth = false;
    bool isUSB = false;
    
    WinMidiSetup::Audio::AudioFormat nativeFormat;
    
    // Latency and buffer defaults reported by WASAPI
    REFERENCE_TIME defaultPeriodicity = 100000; // 10ms in 100ns units
    REFERENCE_TIME minimumPeriodicity = 30000;  // 3ms in 100ns units

    std::string GetDeviceTypeString() const {
        if (isBluetooth) return "Bluetooth";
        if (isUSB) return "USB Audio";
        switch (deviceType) {
            case DeviceType::HDMI_DisplayPort: return "HDMI / DisplayPort";
            case DeviceType::Headphones: return "Headphones";
            case DeviceType::Headset: return "Headset";
            case DeviceType::Speakers: return "Speakers";
            case DeviceType::SPDIF: return "Optical / SPDIF";
            case DeviceType::Virtual: return "Virtual Audio";
            default: return WinMidiSetup::Audio::FormFactorToString(formFactor);
        }
    }

    std::string GetSummary() const {
        std::ostringstream ss;
        ss << friendlyName << " [" << GetDeviceTypeString() << "] - " 
           << nativeFormat.ToString() 
           << (isDefaultPlayback ? " (Default Playback)" : "")
           << (isDefaultCommunication ? " (Default Comm)" : "");
        return ss.str();
    }
};

} // namespace WinMidiSetup::Devices
