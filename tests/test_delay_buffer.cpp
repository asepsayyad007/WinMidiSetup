#include "Synchronization/DelayBuffer.h"
#include <iostream>
#include <cassert>
#include <cmath>

namespace WinMidiSetup::Tests {

void TestDelayBuffer() {
    std::cout << "[TEST] Running DelayBuffer tests...\n";

    using namespace WinMidiSetup::Audio;
    using namespace WinMidiSetup::Synchronization;

    // Test 1: Zero delay passthrough
    {
        DelayBuffer delay(48000, 2, 1000.0);
        delay.SetDelayMs(0.0);

        AudioBufferFloat buf(100, 2);
        for (size_t f = 0; f < 100; ++f) {
            buf.Sample(f, 0) = static_cast<float>(f);
            buf.Sample(f, 1) = static_cast<float>(f * 2);
        }

        AudioBufferFloat outBuf;
        delay.Process(buf, outBuf);

        assert(outBuf.Frames() == 100);
        assert(outBuf.Sample(50, 0) == 50.0f);
        assert(outBuf.Sample(50, 1) == 100.0f);
        std::cout << "  ✓ Zero delay passthrough verified.\n";
    }

    // Test 2: Precise 10ms delay (480 frames at 48kHz)
    {
        DelayBuffer delay(48000, 2, 1000.0);
        delay.SetDelayMs(10.0, true); // 10ms = 480 frames immediate

        // Send 1000 frames of silence followed by an impulse
        AudioBufferFloat warmup(1000, 2);
        warmup.Clear();
        warmup.Sample(100, 0) = 1.0f; // Impulse at frame 100

        AudioBufferFloat outWarmup;
        delay.Process(warmup, outWarmup);

        // Find where the impulse emerged in output
        size_t impulseFrame = 0;
        float maxVal = 0.0f;
        for (size_t f = 0; f < outWarmup.Frames(); ++f) {
            if (outWarmup.Sample(f, 0) > maxVal) {
                maxVal = outWarmup.Sample(f, 0);
                impulseFrame = f;
            }
        }

        // Impulse at 100 + 480 frames delay = frame ~580
        assert(impulseFrame >= 575 && impulseFrame <= 585);
        std::cout << "  ✓ 10ms sample-accurate delay verified (Impulse detected at frame " << impulseFrame << ").\n";
    }

    std::cout << "[TEST] DelayBuffer tests PASSED!\n\n";
}

} // namespace WinMidiSetup::Tests
