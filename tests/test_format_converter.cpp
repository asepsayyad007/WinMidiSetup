#include "Audio/FormatConverter.h"
#include <iostream>
#include <cassert>
#include <cmath>

namespace WinMidiSetup::Tests {

void TestFormatConverter() {
    std::cout << "[TEST] Running FormatConverter tests...\n";

    using namespace WinMidiSetup::Audio;

    // Test 1: Float32 to 16-bit PCM
    {
        AudioFormat pcm16Fmt;
        pcm16Fmt.sampleRate = 48000;
        pcm16Fmt.channels = 2;
        pcm16Fmt.bitsPerSample = 16;
        pcm16Fmt.sampleFormat = SampleFormat::PcmInt16;

        FormatConverter conv;
        conv.SetTargetFormat(pcm16Fmt);

        AudioBufferFloat inFloat(4, 2);
        inFloat.Sample(0, 0) = 0.0f;
        inFloat.Sample(0, 1) = 1.0f; // max positive
        inFloat.Sample(1, 0) = -1.0f; // max negative
        inFloat.Sample(1, 1) = 0.5f; // half positive

        std::vector<uint8_t> outBytes(4 * pcm16Fmt.BytesPerFrame());
        size_t written = conv.Convert(inFloat, outBytes.data(), outBytes.size());
        assert(written == 16);

        const auto* pcmOut = reinterpret_cast<const int16_t*>(outBytes.data());
        assert(pcmOut[0] == 0);
        assert(pcmOut[1] == 32767);
        assert(pcmOut[2] == -32768);
        assert(pcmOut[3] >= 16383 && pcmOut[3] <= 16384);

        std::cout << "  ✓ Float32 -> PCM16 conversion verified.\n";
    }

    // Test 2: Float32 to 24-bit in 32-bit Container PCM
    {
        AudioFormat pcm24In32Fmt;
        pcm24In32Fmt.sampleRate = 48000;
        pcm24In32Fmt.channels = 2;
        pcm24In32Fmt.bitsPerSample = 32;
        pcm24In32Fmt.sampleFormat = SampleFormat::PcmInt24In32;

        FormatConverter conv;
        conv.SetTargetFormat(pcm24In32Fmt);

        AudioBufferFloat inFloat(2, 2);
        inFloat.Sample(0, 0) = 1.0f;
        inFloat.Sample(0, 1) = -1.0f;

        std::vector<uint8_t> outBytes(2 * pcm24In32Fmt.BytesPerFrame());
        size_t written = conv.Convert(inFloat, outBytes.data(), outBytes.size());
        assert(written == 16);

        const auto* pcmOut = reinterpret_cast<const int32_t*>(outBytes.data());
        assert((pcmOut[0] >> 8) == 8388607);
        assert((pcmOut[1] >> 8) == -8388608);

        std::cout << "  ✓ Float32 -> PCM24In32 conversion verified.\n";
    }

    // Test 3: 5.1 Surround to Stereo Downmixing
    {
        AudioFormat stereoFmt;
        stereoFmt.sampleRate = 48000;
        stereoFmt.channels = 2;
        stereoFmt.sampleFormat = SampleFormat::Float32;

        FormatConverter conv;
        conv.SetTargetFormat(stereoFmt);

        // 5.1 input: FL, FR, FC, LFE, BL, BR
        AudioBufferFloat inSurround(1, 6);
        inSurround.Sample(0, 0) = 1.0f; // FL = 1.0
        inSurround.Sample(0, 1) = 0.0f; // FR = 0.0
        inSurround.Sample(0, 2) = 0.0f; // FC = 0.0
        inSurround.Sample(0, 3) = 0.0f; // LFE = 0.0
        inSurround.Sample(0, 4) = 0.0f; // BL = 0.0
        inSurround.Sample(0, 5) = 0.0f; // BR = 0.0

        std::vector<uint8_t> outBytes(1 * stereoFmt.BytesPerFrame());
        conv.Convert(inSurround, outBytes.data(), outBytes.size());

        const auto* outFloat = reinterpret_cast<const float*>(outBytes.data());
        assert(std::fabs(outFloat[0] - 1.0f) < 1e-5f);
        assert(std::fabs(outFloat[1] - 0.0f) < 1e-5f);

        std::cout << "  ✓ 5.1 Surround -> Stereo ITU-R downmixing verified.\n";
    }

    std::cout << "[TEST] FormatConverter tests PASSED!\n\n";
}

} // namespace WinMidiSetup::Tests
