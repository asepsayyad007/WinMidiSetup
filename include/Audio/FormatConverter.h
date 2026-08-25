#pragma once

#include "Audio/AudioCommon.h"
#include "Audio/AudioBuffer.h"
#include <vector>
#include <cstdint>

namespace WinMidiSetup::Audio {

class FormatConverter {
public:
    FormatConverter() = default;

    // Configure the converter for a specific destination format
    void SetTargetFormat(const AudioFormat& targetFormat);
    const AudioFormat& GetTargetFormat() const { return m_targetFormat; }

    // Convert internal float buffer to destination format bytes
    // Returns number of bytes written
    size_t Convert(const AudioBufferFloat& input, uint8_t* outputBuffer, size_t maxOutputBytes);

    // Convert raw input buffer of source format to internal float buffer
    void ConvertToFloat(const uint8_t* inputBuffer, size_t inputFrames, const AudioFormat& sourceFormat, AudioBufferFloat& output);

private:
    void ConvertFloatToPcm16(const AudioBufferFloat& input, uint8_t* output);
    void ConvertFloatToPcm24Packed(const AudioBufferFloat& input, uint8_t* output);
    void ConvertFloatToPcm24In32(const AudioBufferFloat& input, uint8_t* output);
    void ConvertFloatToPcm32(const AudioBufferFloat& input, uint8_t* output);
    void ConvertFloatToFloat32(const AudioBufferFloat& input, uint8_t* output);

    // Channel mapping scratch buffer
    void AdaptChannels(const AudioBufferFloat& input, AudioBufferFloat& adapted);

    AudioFormat m_targetFormat;
    AudioBufferFloat m_channelAdaptedBuffer;
};

} // namespace WinMidiSetup::Audio
