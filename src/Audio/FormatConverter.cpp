#include "Audio/FormatConverter.h"
#include <cmath>
#include <algorithm>

namespace WinMidiSetup::Audio {

static inline float ClampFloat(float val) {
    if (val > 1.0f) return 1.0f;
    if (val < -1.0f) return -1.0f;
    return val;
}

void FormatConverter::SetTargetFormat(const AudioFormat& targetFormat) {
    m_targetFormat = targetFormat;
}

void FormatConverter::AdaptChannels(const AudioBufferFloat& input, AudioBufferFloat& adapted) {
    size_t inFrames = input.Frames();
    uint16_t inChannels = input.Channels();
    uint16_t outChannels = m_targetFormat.channels;

    if (inChannels == outChannels) {
        // Direct copy if channel counts match
        adapted.Resize(inFrames, outChannels);
        if (input.Data() && adapted.Data()) {
            std::memcpy(adapted.Data(), input.Data(), inFrames * inChannels * sizeof(float));
        }
        return;
    }

    adapted.Resize(inFrames, outChannels);

    if (inChannels == 1 && outChannels >= 2) {
        // Mono to Stereo / Multi-channel: duplicate to L and R, zero rest
        for (size_t f = 0; f < inFrames; ++f) {
            float val = input.Sample(f, 0);
            adapted.Sample(f, 0) = val;
            adapted.Sample(f, 1) = val;
            for (uint16_t c = 2; c < outChannels; ++c) {
                adapted.Sample(f, c) = 0.0f;
            }
        }
    } else if (inChannels == 2 && outChannels == 1) {
        // Stereo to Mono: average L and R
        for (size_t f = 0; f < inFrames; ++f) {
            float l = input.Sample(f, 0);
            float r = input.Sample(f, 1);
            adapted.Sample(f, 0) = (l + r) * 0.5f;
        }
    } else if (inChannels == 2 && outChannels > 2) {
        // Stereo to 5.1 / 7.1 Surround: L to Front Left, R to Front Right, silence in others
        for (size_t f = 0; f < inFrames; ++f) {
            adapted.Sample(f, 0) = input.Sample(f, 0);
            adapted.Sample(f, 1) = input.Sample(f, 1);
            for (uint16_t c = 2; c < outChannels; ++c) {
                adapted.Sample(f, c) = 0.0f;
            }
        }
    } else if (inChannels >= 6 && outChannels == 2) {
        // 5.1 (FL, FR, FC, LFE, BL, BR) downmix to Stereo (ITU-R BS.775-1)
        // L = FL + 0.707 * FC + 0.707 * BL
        // R = FR + 0.707 * FC + 0.707 * BR
        constexpr float INV_SQRT2 = 0.70710678f;
        for (size_t f = 0; f < inFrames; ++f) {
            float fl = input.Sample(f, 0);
            float fr = input.Sample(f, 1);
            float fc = (inChannels > 2) ? input.Sample(f, 2) : 0.0f;
            float bl = (inChannels > 4) ? input.Sample(f, 4) : 0.0f;
            float br = (inChannels > 5) ? input.Sample(f, 5) : 0.0f;

            adapted.Sample(f, 0) = fl + (fc * INV_SQRT2) + (bl * INV_SQRT2);
            adapted.Sample(f, 1) = fr + (fc * INV_SQRT2) + (br * INV_SQRT2);
        }
    } else {
        // Generic fallback: copy minimum channels, zero remaining
        uint16_t minCh = std::min(inChannels, outChannels);
        for (size_t f = 0; f < inFrames; ++f) {
            for (uint16_t c = 0; c < minCh; ++c) {
                adapted.Sample(f, c) = input.Sample(f, c);
            }
            for (uint16_t c = minCh; c < outChannels; ++c) {
                adapted.Sample(f, c) = 0.0f;
            }
        }
    }
}

size_t FormatConverter::Convert(const AudioBufferFloat& input, uint8_t* outputBuffer, size_t maxOutputBytes) {
    if (!outputBuffer || input.Frames() == 0) return 0;

    AdaptChannels(input, m_channelAdaptedBuffer);

    size_t requiredBytes = m_channelAdaptedBuffer.Frames() * m_targetFormat.BytesPerFrame();
    if (requiredBytes > maxOutputBytes) {
        // Cannot fit
        return 0;
    }

    switch (m_targetFormat.sampleFormat) {
        case SampleFormat::Float32:
            ConvertFloatToFloat32(m_channelAdaptedBuffer, outputBuffer);
            break;
        case SampleFormat::PcmInt16:
            ConvertFloatToPcm16(m_channelAdaptedBuffer, outputBuffer);
            break;
        case SampleFormat::PcmInt24In32:
            ConvertFloatToPcm24In32(m_channelAdaptedBuffer, outputBuffer);
            break;
        case SampleFormat::PcmInt24Packed:
            ConvertFloatToPcm24Packed(m_channelAdaptedBuffer, outputBuffer);
            break;
        case SampleFormat::PcmInt32:
            ConvertFloatToPcm32(m_channelAdaptedBuffer, outputBuffer);
            break;
        default:
            ConvertFloatToFloat32(m_channelAdaptedBuffer, outputBuffer);
            break;
    }

    return requiredBytes;
}

void FormatConverter::ConvertFloatToFloat32(const AudioBufferFloat& input, uint8_t* output) {
    auto* outFloat = reinterpret_cast<float*>(output);
    size_t totalSamples = input.TotalSamples();
    const float* inFloat = input.Data();
    for (size_t i = 0; i < totalSamples; ++i) {
        outFloat[i] = ClampFloat(inFloat[i]);
    }
}

void FormatConverter::ConvertFloatToPcm16(const AudioBufferFloat& input, uint8_t* output) {
    auto* outPcm = reinterpret_cast<int16_t*>(output);
    size_t totalSamples = input.TotalSamples();
    const float* inFloat = input.Data();
    for (size_t i = 0; i < totalSamples; ++i) {
        float sample = ClampFloat(inFloat[i]);
        outPcm[i] = static_cast<int16_t>(sample >= 0.0f ? sample * 32767.0f : sample * 32768.0f);
    }
}

void FormatConverter::ConvertFloatToPcm24Packed(const AudioBufferFloat& input, uint8_t* output) {
    size_t totalSamples = input.TotalSamples();
    const float* inFloat = input.Data();
    size_t byteIdx = 0;

    for (size_t i = 0; i < totalSamples; ++i) {
        float sample = ClampFloat(inFloat[i]);
        int32_t val = static_cast<int32_t>(sample >= 0.0f ? sample * 8388607.0f : sample * 8388608.0f);
        output[byteIdx + 0] = static_cast<uint8_t>(val & 0xFF);
        output[byteIdx + 1] = static_cast<uint8_t>((val >> 8) & 0xFF);
        output[byteIdx + 2] = static_cast<uint8_t>((val >> 16) & 0xFF);
        byteIdx += 3;
    }
}

void FormatConverter::ConvertFloatToPcm24In32(const AudioBufferFloat& input, uint8_t* output) {
    auto* outPcm = reinterpret_cast<int32_t*>(output);
    size_t totalSamples = input.TotalSamples();
    const float* inFloat = input.Data();
    for (size_t i = 0; i < totalSamples; ++i) {
        float sample = ClampFloat(inFloat[i]);
        // 24-bit in upper 24 bits of 32-bit container
        int32_t val24 = static_cast<int32_t>(sample >= 0.0f ? sample * 8388607.0f : sample * 8388608.0f);
        outPcm[i] = val24 << 8;
    }
}

void FormatConverter::ConvertFloatToPcm32(const AudioBufferFloat& input, uint8_t* output) {
    auto* outPcm = reinterpret_cast<int32_t*>(output);
    size_t totalSamples = input.TotalSamples();
    const float* inFloat = input.Data();
    for (size_t i = 0; i < totalSamples; ++i) {
        float sample = ClampFloat(inFloat[i]);
        outPcm[i] = static_cast<int32_t>(sample >= 0.0f ? sample * 2147483647.0f : sample * 2147483648.0f);
    }
}

void FormatConverter::ConvertToFloat(const uint8_t* inputBuffer, size_t inputFrames, const AudioFormat& sourceFormat, AudioBufferFloat& output) {
    if (!inputBuffer || inputFrames == 0) {
        output.Clear();
        return;
    }

    output.Resize(inputFrames, sourceFormat.channels);
    size_t totalSamples = inputFrames * sourceFormat.channels;

    if (sourceFormat.sampleFormat == SampleFormat::Float32) {
        const auto* inFloat = reinterpret_cast<const float*>(inputBuffer);
        std::memcpy(output.Data(), inFloat, totalSamples * sizeof(float));
    } else if (sourceFormat.sampleFormat == SampleFormat::PcmInt16) {
        const auto* inPcm16 = reinterpret_cast<const int16_t*>(inputBuffer);
        for (size_t i = 0; i < totalSamples; ++i) {
            output.Data()[i] = inPcm16[i] / 32768.0f;
        }
    } else if (sourceFormat.sampleFormat == SampleFormat::PcmInt24Packed) {
        for (size_t i = 0; i < totalSamples; ++i) {
            size_t offset = i * 3;
            int32_t val = (inputBuffer[offset]) | (inputBuffer[offset + 1] << 8) | (inputBuffer[offset + 2] << 16);
            if (val & 0x800000) {
                val |= ~0xFFFFFF; // Sign extend
            }
            output.Data()[i] = val / 8388608.0f;
        }
    } else if (sourceFormat.sampleFormat == SampleFormat::PcmInt24In32) {
        const auto* inPcm32 = reinterpret_cast<const int32_t*>(inputBuffer);
        for (size_t i = 0; i < totalSamples; ++i) {
            int32_t val24 = inPcm32[i] >> 8;
            output.Data()[i] = val24 / 8388608.0f;
        }
    } else if (sourceFormat.sampleFormat == SampleFormat::PcmInt32) {
        const auto* inPcm32 = reinterpret_cast<const int32_t*>(inputBuffer);
        for (size_t i = 0; i < totalSamples; ++i) {
            output.Data()[i] = static_cast<float>(inPcm32[i] / 2147483648.0);
        }
    }
}

} // namespace WinMidiSetup::Audio
