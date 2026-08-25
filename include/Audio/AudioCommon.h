#pragma once

#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <wrl/implements.h>
#include <avrt.h>
#include <ksmedia.h>
#include <propkeydef.h>
#include <string>
#include <sstream>
#include <iomanip>

namespace WinMidiSetup::Audio {

// Well-known Property Keys for Audio Devices
// PKEY_Device_FriendlyName: {a45c254e-df1c-4efd-8020-67d146a850e0}, 14
inline constexpr PROPERTYKEY PKEY_Device_FriendlyName_Key = {
    { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14
};

// PKEY_DeviceInterface_FriendlyName: {026e516e-b814-414b-83cd-856d6fef4822}, 2
inline constexpr PROPERTYKEY PKEY_DeviceInterface_FriendlyName_Key = {
    { 0x026e516e, 0xb814, 0x414b, { 0x83, 0xcd, 0x85, 0x6d, 0x6f, 0xef, 0x48, 0x22 } }, 2
};

// PKEY_Device_DeviceDesc: {a45c254e-df1c-4efd-8020-67d146a850e0}, 2
inline constexpr PROPERTYKEY PKEY_Device_DeviceDesc_Key = {
    { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 2
};

// PKEY_AudioEndpoint_FormFactor: {1da5d803-d492-4edd-8c23-e0c0ffee7f0e}, 0
inline constexpr PROPERTYKEY PKEY_AudioEndpoint_FormFactor_Key = {
    { 0x1da5d803, 0xd492, 0x4edd, { 0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e } }, 0
};

using Microsoft::WRL::ComPtr;

// Scoped COM Initializer for thread-safe COM apartment management
class ScopedCoInitialize {
public:
    explicit ScopedCoInitialize(DWORD coInit = COINIT_MULTITHREADED) {
        m_hr = CoInitializeEx(nullptr, coInit);
    }
    ~ScopedCoInitialize() {
        if (SUCCEEDED(m_hr)) {
            CoUninitialize();
        }
    }
    bool Succeeded() const { return SUCCEEDED(m_hr); }
    HRESULT Result() const { return m_hr; }

private:
    HRESULT m_hr;
};

// Translates WASAPI HRESULTs into clean, actionable, human-friendly error messages
inline std::string FormatAudioError(HRESULT hr, const std::string& context = "") {
    std::ostringstream ss;
    if (!context.empty()) {
        ss << context << ": ";
    }

    switch (hr) {
        case S_OK:
            ss << "Success";
            break;
        case AUDCLNT_E_NOT_INITIALIZED:
            ss << "Audio client has not been initialized.";
            break;
        case AUDCLNT_E_ALREADY_INITIALIZED:
            ss << "Audio client is already initialized.";
            break;
        case AUDCLNT_E_WRONG_ENDPOINT_TYPE:
            ss << "Audio endpoint type mismatch.";
            break;
        case AUDCLNT_E_DEVICE_INVALIDATED:
            ss << "Audio device was disconnected or invalidated.";
            break;
        case AUDCLNT_E_NOT_STOPPED:
            ss << "Audio stream is currently running and must be stopped first.";
            break;
        case AUDCLNT_E_BUFFER_TOO_LARGE:
            ss << "Requested audio buffer size exceeds the hardware limit.";
            break;
        case AUDCLNT_E_OUT_OF_ORDER:
            ss << "Audio buffer acquisition called out of order.";
            break;
        case AUDCLNT_E_UNSUPPORTED_FORMAT:
            ss << "The audio endpoint does not support the requested audio format (sample rate/channels).";
            break;
        case AUDCLNT_E_INVALID_SIZE:
            ss << "Invalid audio buffer size.";
            break;
        case AUDCLNT_E_DEVICE_IN_USE:
            ss << "The audio device is in exclusive use by another application.";
            break;
        case AUDCLNT_E_BUFFER_OPERATION_PENDING:
            ss << "Audio buffer operation is still pending.";
            break;
        case AUDCLNT_E_THREAD_NOT_REGISTERED:
            ss << "The thread has not been registered with MMCSS.";
            break;
        case AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED:
            ss << "Exclusive mode is disabled in Windows sound settings for this device.";
            break;
        case AUDCLNT_E_ENDPOINT_CREATE_FAILED:
            ss << "Failed to create audio endpoint.";
            break;
        case AUDCLNT_E_SERVICE_NOT_RUNNING:
            ss << "Windows Audio Service (Audiosrv) is not running.";
            break;
        case AUDCLNT_E_EVENTHANDLE_NOT_EXPECTED:
            ss << "Event handle not expected for stream type.";
            break;
        case AUDCLNT_E_EXCLUSIVE_MODE_ONLY:
            ss << "Endpoint requires exclusive mode.";
            break;
        case AUDCLNT_E_BUFDURATION_PERIOD_NOT_EQUAL:
            ss << "Buffer duration and periodicity must match.";
            break;
        case AUDCLNT_E_EVENTHANDLE_NOT_SET:
            ss << "Event-driven buffer requires an event handle to be set.";
            break;
        case AUDCLNT_E_INCORRECT_BUFFER_SIZE:
            ss << "Incorrect buffer size.";
            break;
        case AUDCLNT_E_BUFFER_SIZE_ERROR:
            ss << "Audio buffer size error.";
            break;
        case AUDCLNT_E_CPUUSAGE_EXCEEDED:
            ss << "Audio processing thread CPU quota exceeded.";
            break;
        case AUDCLNT_E_BUFFER_ERROR:
            ss << "Audio buffer error.";
            break;
        case AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED:
            ss << "Buffer size is not aligned to the audio block size.";
            break;
        case AUDCLNT_E_INVALID_DEVICE_PERIOD:
            ss << "Invalid device periodicity.";
            break;
        case AUDCLNT_E_INVALID_STREAM_FLAG:
            ss << "Invalid stream flag.";
            break;
        case AUDCLNT_E_OFFLOAD_MODE_ONLY:
            ss << "Audio endpoint is offload mode only.";
            break;
        case AUDCLNT_E_NONOFFLOAD_MODE_ONLY:
            ss << "Audio endpoint is non-offload mode only.";
            break;
        case AUDCLNT_E_RESOURCES_INVALIDATED:
            ss << "Audio hardware resources invalidated.";
            break;
        case AUDCLNT_E_RAW_MODE_UNSUPPORTED:
            ss << "Audio raw processing mode unsupported.";
            break;
        case E_INVALIDARG:
            ss << "Invalid argument passed to audio API.";
            break;
        case E_POINTER:
            ss << "Null pointer passed to audio API.";
            break;
        case E_OUTOFMEMORY:
            ss << "Out of memory.";
            break;
        case E_NOINTERFACE:
            ss << "Requested interface not supported by audio endpoint.";
            break;
        default: {
            char hexStr[32];
            sprintf_s(hexStr, " (HRESULT 0x%08X)", static_cast<unsigned int>(hr));
            ss << "Windows Core Audio error" << hexStr;
            break;
        }
    }
    return ss.str();
}

// Convert wide string to UTF-8 std::string
inline std::string WideToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) return std::string();
    int sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
    std::string str(sizeNeeded, 0);
    WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), &str[0], sizeNeeded, nullptr, nullptr);
    return str;
}

// Convert UTF-8 std::string to wide string
inline std::wstring Utf8ToWide(const std::string& str) {
    if (str.empty()) return std::wstring();
    int sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
    std::wstring wstr(sizeNeeded, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), &wstr[0], sizeNeeded);
    return wstr;
}

// Convert Endpoint FormFactor enum to human-readable string
inline std::string FormFactorToString(EndpointFormFactor formFactor) {
    switch (formFactor) {
        case RemoteNetworkDevice: return "Remote Network Device";
        case Speakers:            return "Speakers";
        case LineLevel:           return "Line Out / 3.5mm";
        case Headphones:          return "Headphones";
        case Microphone:          return "Microphone";
        case Headset:             return "Headset";
        case Handset:             return "Handset";
        case UnknownDigitalPassthrough: return "Digital Audio";
        case SPDIF:               return "SPDIF / Optical";
        case DigitalAudioDisplayDevice: return "HDMI / DisplayPort";
        default:                  return "Audio Device";
    }
}

// Standard Sample Formats supported in the engine
enum class SampleFormat {
    Unknown,
    PcmInt16,
    PcmInt24In32,
    PcmInt24Packed,
    PcmInt32,
    Float32
};

struct AudioFormat {
    uint32_t sampleRate = 48000;
    uint16_t channels = 2;
    uint16_t bitsPerSample = 32;
    SampleFormat sampleFormat = SampleFormat::Float32;
    uint32_t channelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;

    uint32_t BytesPerFrame() const {
        return channels * (bitsPerSample / 8);
    }

    std::string ToString() const {
        std::ostringstream ss;
        ss << sampleRate << " Hz · " << channels << " ch · " << bitsPerSample << "-bit ";
        switch (sampleFormat) {
            case SampleFormat::Float32: ss << "(Float)"; break;
            case SampleFormat::PcmInt16: ss << "(16-bit PCM)"; break;
            case SampleFormat::PcmInt24In32: ss << "(24-bit in 32 PCM)"; break;
            case SampleFormat::PcmInt24Packed: ss << "(24-bit Packed PCM)"; break;
            case SampleFormat::PcmInt32: ss << "(32-bit PCM)"; break;
            default: ss << "(Unknown)"; break;
        }
        return ss.str();
    }
};

} // namespace WinMidiSetup::Audio
