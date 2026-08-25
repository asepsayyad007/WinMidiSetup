#pragma once

#include <cstdint>
#include <atomic>
#include <chrono>

namespace WinMidiSetup::Synchronization {

class ClockDriftEstimator {
public:
    explicit ClockDriftEstimator(size_t targetBufferFrames = 2400); // ~50ms target watermark
    ~ClockDriftEstimator() = default;

    void Configure(size_t targetBufferFrames);
    void Reset();

    // Update with current buffer fill level
    // Returns recommended resampling speed ratio (e.g. 1.00002 for +20 PPM speedup)
    double Update(size_t currentBufferFrames, size_t framesProcessed);

    // Get current estimated drift in PPM (Parts Per Million)
    double GetDriftPPM() const { return m_driftPPM.load(); }
    double GetCurrentRatio() const { return m_currentRatio.load(); }

private:
    size_t m_targetFrames = 2400;
    std::atomic<double> m_currentRatio{1.0};
    std::atomic<double> m_driftPPM{0.0};

    // PI controller state
    double m_integralError = 0.0;
    double m_kp = 0.000005; // Proportional gain
    double m_ki = 0.0000002; // Integral gain
    size_t m_sampleCounter = 0;
};

} // namespace WinMidiSetup::Synchronization
