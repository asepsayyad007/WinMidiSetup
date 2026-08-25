#pragma once

#include "Audio/AudioCommon.h"
#include "Audio/AudioBuffer.h"
#include <cstddef>
#include <string>

namespace WinMidiSetup::Audio {

enum class AudioSourceType {
    TestTone,
    WASAPILoopback,
    ProcessLoopback,
    VirtualEndpoint
};

class IAudioSource {
public:
    virtual ~IAudioSource() = default;

    virtual bool Initialize(const AudioFormat& format) = 0;
    virtual void Shutdown() = 0;

    virtual bool Start() = 0;
    virtual void Stop() = 0;
    virtual bool IsRunning() const = 0;

    // Fills 'output' with up to 'requestedFrames' in 32-bit float internal format
    // Returns actual number of frames read/generated
    virtual size_t ReadFrames(AudioBufferFloat& output, size_t requestedFrames) = 0;

    virtual AudioFormat GetFormat() const = 0;
    virtual AudioSourceType GetSourceType() const = 0;
    virtual std::string GetSourceName() const = 0;
};

} // namespace WinMidiSetup::Audio
