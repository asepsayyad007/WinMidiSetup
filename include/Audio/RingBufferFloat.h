#pragma once

#include "Audio/AudioBuffer.h"
#include <vector>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace WinMidiSetup::Audio {

// High-performance Lock-Free Single-Producer Single-Consumer (SPSC) Ring Buffer for Audio Frames
class RingBufferFloat {
public:
    explicit RingBufferFloat(size_t capacityFrames = 192000, uint16_t channels = 2)
        : m_channels(channels), m_capacity(capacityFrames), m_buffer(capacityFrames * channels, 0.0f) {
        m_writeIndex.store(0, std::memory_order_relaxed);
        m_readIndex.store(0, std::memory_order_relaxed);
    }

    void Resize(size_t capacityFrames, uint16_t channels) {
        Reset();
        m_channels = channels;
        m_capacity = capacityFrames;
        m_buffer.assign(capacityFrames * channels, 0.0f);
    }

    void Reset() {
        m_writeIndex.store(0, std::memory_order_release);
        m_readIndex.store(0, std::memory_order_release);
    }

    size_t AvailableForRead() const {
        size_t w = m_writeIndex.load(std::memory_order_acquire);
        size_t r = m_readIndex.load(std::memory_order_relaxed);
        if (w >= r) {
            return w - r;
        }
        return m_capacity - (r - w);
    }

    size_t AvailableForWrite() const {
        return (m_capacity - 1) - AvailableForRead();
    }

    size_t Capacity() const { return m_capacity; }
    uint16_t Channels() const { return m_channels; }

    // Producer writes frames (Interleaved Float)
    size_t Write(const float* source, size_t frames) {
        if (!source || frames == 0) return 0;

        size_t available = AvailableForWrite();
        size_t toWrite = std::min(frames, available);
        if (toWrite == 0) return 0;

        size_t w = m_writeIndex.load(std::memory_order_relaxed);
        size_t firstPart = std::min(toWrite, m_capacity - w);
        size_t secondPart = toWrite - firstPart;

        std::memcpy(&m_buffer[w * m_channels], source, firstPart * m_channels * sizeof(float));
        if (secondPart > 0) {
            std::memcpy(&m_buffer[0], source + (firstPart * m_channels), secondPart * m_channels * sizeof(float));
        }

        size_t nextW = (w + toWrite) % m_capacity;
        m_writeIndex.store(nextW, std::memory_order_release);
        return toWrite;
    }

    // Consumer reads frames (Interleaved Float)
    size_t Read(float* destination, size_t frames) {
        if (!destination || frames == 0) return 0;

        size_t available = AvailableForRead();
        size_t toRead = std::min(frames, available);
        if (toRead == 0) return 0;

        size_t r = m_readIndex.load(std::memory_order_relaxed);
        size_t firstPart = std::min(toRead, m_capacity - r);
        size_t secondPart = toRead - firstPart;

        std::memcpy(destination, &m_buffer[r * m_channels], firstPart * m_channels * sizeof(float));
        if (secondPart > 0) {
            std::memcpy(destination + (firstPart * m_channels), &m_buffer[0], secondPart * m_channels * sizeof(float));
        }

        size_t nextR = (r + toRead) % m_capacity;
        m_readIndex.store(nextR, std::memory_order_release);
        return toRead;
    }

    // Consumer peeks without advancing read pointer
    size_t Peek(float* destination, size_t frames, size_t offsetFromRead = 0) const {
        if (!destination || frames == 0) return 0;

        size_t available = AvailableForRead();
        if (offsetFromRead >= available) return 0;

        size_t toRead = std::min(frames, available - offsetFromRead);
        if (toRead == 0) return 0;

        size_t r = (m_readIndex.load(std::memory_order_acquire) + offsetFromRead) % m_capacity;
        size_t firstPart = std::min(toRead, m_capacity - r);
        size_t secondPart = toRead - firstPart;

        std::memcpy(destination, &m_buffer[r * m_channels], firstPart * m_channels * sizeof(float));
        if (secondPart > 0) {
            std::memcpy(destination + (firstPart * m_channels), &m_buffer[0], secondPart * m_channels * sizeof(float));
        }

        return toRead;
    }

private:
    uint16_t m_channels = 2;
    size_t m_capacity = 192000;
    std::vector<float> m_buffer;
    alignas(64) std::atomic<size_t> m_writeIndex{0};
    alignas(64) std::atomic<size_t> m_readIndex{0};
};

} // namespace WinMidiSetup::Audio
