#include "Audio/RingBufferFloat.h"
#include <iostream>
#include <cassert>
#include <thread>
#include <vector>

namespace WinMidiSetup::Tests {

void TestRingBuffer() {
    std::cout << "[TEST] Running RingBufferFloat tests...\n";

    using namespace WinMidiSetup::Audio;

    // Test 1: Basic write and read
    {
        RingBufferFloat rb(1024, 2);
        assert(rb.AvailableForRead() == 0);
        assert(rb.AvailableForWrite() == 1023);

        std::vector<float> writeData(200 * 2);
        for (size_t i = 0; i < writeData.size(); ++i) {
            writeData[i] = static_cast<float>(i + 1);
        }

        size_t written = rb.Write(writeData.data(), 200);
        assert(written == 200);
        assert(rb.AvailableForRead() == 200);

        std::vector<float> readData(200 * 2, 0.0f);
        size_t read = rb.Read(readData.data(), 200);
        assert(read == 200);
        assert(rb.AvailableForRead() == 0);

        for (size_t i = 0; i < readData.size(); ++i) {
            assert(readData[i] == writeData[i]);
        }
        std::cout << "  ✓ Basic write/read verified.\n";
    }

    // Test 2: Wrap-around across boundary
    {
        RingBufferFloat rb(256, 2);
        std::vector<float> chunk1(200 * 2, 1.0f);
        std::vector<float> chunk2(100 * 2, 2.0f);

        rb.Write(chunk1.data(), 200);
        std::vector<float> tempRead(150 * 2);
        rb.Read(tempRead.data(), 150); // Now read pointer is at 150

        // Next write will cross index 256 and wrap around to 0
        size_t written2 = rb.Write(chunk2.data(), 100);
        assert(written2 == 100);

        std::vector<float> finalRead(150 * 2);
        size_t totalRead = rb.Read(finalRead.data(), 150);
        assert(totalRead == 150);
        // First 50 frames should be 1.0f, next 100 frames should be 2.0f
        assert(finalRead[0] == 1.0f);
        assert(finalRead[49 * 2] == 1.0f);
        assert(finalRead[50 * 2] == 2.0f);
        assert(finalRead[149 * 2] == 2.0f);
        std::cout << "  ✓ Buffer wrap-around verified.\n";
    }

    // Test 3: Concurrent Producer-Consumer Thread Stress Test
    {
        RingBufferFloat rb(4096, 2);
        constexpr size_t TOTAL_FRAMES = 100000;
        std::atomic<bool> producerDone{false};

        std::thread producer([&]() {
            std::vector<float> buf(128 * 2);
            size_t framesSent = 0;
            while (framesSent < TOTAL_FRAMES) {
                size_t chunk = std::min<size_t>(128, TOTAL_FRAMES - framesSent);
                for (size_t f = 0; f < chunk; ++f) {
                    buf[f * 2 + 0] = static_cast<float>(framesSent + f);
                    buf[f * 2 + 1] = static_cast<float>(framesSent + f);
                }
                size_t w = rb.Write(buf.data(), chunk);
                framesSent += w;
                if (w == 0) {
                    std::this_thread::yield();
                }
            }
            producerDone.store(true);
        });

        std::thread consumer([&]() {
            std::vector<float> buf(128 * 2);
            size_t framesReceived = 0;
            while (framesReceived < TOTAL_FRAMES) {
                size_t r = rb.Read(buf.data(), 128);
                for (size_t f = 0; f < r; ++f) {
                    float expected = static_cast<float>(framesReceived + f);
                    assert(buf[f * 2 + 0] == expected);
                    assert(buf[f * 2 + 1] == expected);
                }
                framesReceived += r;
                if (r == 0) {
                    std::this_thread::yield();
                }
            }
        });

        producer.join();
        consumer.join();
        std::cout << "  ✓ Lock-free concurrent SPSC stress test (100k frames) passed.\n";
    }

    std::cout << "[TEST] RingBufferFloat tests PASSED!\n\n";
}

} // namespace WinMidiSetup::Tests
