#include "Synchronization/AudioResampler.h"
#include <iostream>
#include <cassert>
#include <cmath>

namespace WinMidiSetup::Tests {

void TestResampler() {
    std::cout << "[TEST] Running AudioResampler tests...\n";

    using namespace WinMidiSetup::Audio;
    using namespace WinMidiSetup::Synchronization;

    // Test 1: 1:1 Passthrough at identical sample rates
    {
        AudioResampler resampler(48000, 48000, 2);
        AudioBufferFloat inBuf(480, 2);
        for (size_t f = 0; f < 480; ++f) {
            inBuf.Sample(f, 0) = std::sin(f * 0.1f);
            inBuf.Sample(f, 1) = std::cos(f * 0.1f);
        }

        AudioBufferFloat outBuf;
        size_t outFrames = resampler.Process(inBuf, outBuf);
        assert(outFrames == 480);
        assert(std::fabs(outBuf.Sample(10, 0) - inBuf.Sample(10, 0)) < 1e-5f);
        std::cout << "  ✓ 1:1 Passthrough verified.\n";
    }

    // Test 2: Upsampling 44.1kHz to 48kHz
    {
        AudioResampler resampler(44100, 48000, 2);
        AudioBufferFloat inBuf(441, 2);
        for (size_t f = 0; f < 441; ++f) {
            inBuf.Sample(f, 0) = 0.5f;
            inBuf.Sample(f, 1) = -0.5f;
        }

        AudioBufferFloat outBuf;
        size_t outFrames = resampler.Process(inBuf, outBuf);
        // 441 * (48000 / 44100) = 480 frames
        assert(outFrames >= 478 && outFrames <= 482);
        std::cout << "  ✓ Upsampling 44.1kHz -> 48kHz verified (" << outFrames << " frames).\n";
    }

    // Test 3: Downsampling 96kHz to 48kHz
    {
        AudioResampler resampler(96000, 48000, 2);
        AudioBufferFloat inBuf(960, 2);
        for (size_t f = 0; f < 960; ++f) {
            inBuf.Sample(f, 0) = 0.75f;
            inBuf.Sample(f, 1) = 0.25f;
        }

        AudioBufferFloat outBuf;
        size_t outFrames = resampler.Process(inBuf, outBuf);
        assert(outFrames >= 478 && outFrames <= 482);
        std::cout << "  ✓ Downsampling 96kHz -> 48kHz verified (" << outFrames << " frames).\n";
    }

    // Test 4: Clock Drift Modulation (+200 PPM)
    {
        AudioResampler resampler(48000, 48000, 2);
        resampler.SetDriftCorrectionRatio(1.0002); // +200 PPM speedup
        assert(std::fabs(resampler.GetDriftCorrectionRatio() - 1.0002) < 1e-6);

        AudioBufferFloat inBuf(4800, 2);
        AudioBufferFloat outBuf;
        size_t outFrames = resampler.Process(inBuf, outBuf);
        assert(outFrames > 0);
        std::cout << "  ✓ Dynamic Drift modulation ratio verified.\n";
    }

    std::cout << "[TEST] AudioResampler tests PASSED!\n\n";
}

} // namespace WinMidiSetup::Tests
