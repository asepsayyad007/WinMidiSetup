#include "Synchronization/ClockDriftEstimator.h"
#include <cmath>
#include <algorithm>

namespace WinMidiSetup::Synchronization {

ClockDriftEstimator::ClockDriftEstimator(size_t targetBufferFrames) {
    Configure(targetBufferFrames);
}

void ClockDriftEstimator::Configure(size_t targetBufferFrames) {
    m_targetFrames = targetBufferFrames > 0 ? targetBufferFrames : 2400;
    Reset();
}

void ClockDriftEstimator::Reset() {
    m_integralError = 0.0;
    m_sampleCounter = 0;
    m_currentRatio.store(1.0);
    m_driftPPM.store(0.0);
}

double ClockDriftEstimator::Update(size_t currentBufferFrames, size_t framesProcessed) {
    m_sampleCounter += framesProcessed;

    // We update PI calculation every ~480 frames (~10ms)
    if (m_sampleCounter >= 480) {
        m_sampleCounter = 0;

        double error = static_cast<double>(currentBufferFrames) - static_cast<double>(m_targetFrames);
        m_integralError += error * 0.01;
        // Clamp integral windup
        m_integralError = std::clamp(m_integralError, -2000.0, 2000.0);

        // Compute correction: if current > target, output needs to speed up (ratio > 1.0)
        // If current < target, output needs to slow down (ratio < 1.0)
        double delta = (error * m_kp) + (m_integralError * m_ki);
        // Clamp maximum correction to +/- 0.1% (+/- 1000 PPM) to ensure pitch shifts remain completely inaudible
        delta = std::clamp(delta, -0.001, 0.001);

        double ratio = 1.0 + delta;
        m_currentRatio.store(ratio, std::memory_order_relaxed);
        m_driftPPM.store(delta * 1000000.0, std::memory_order_relaxed);
    }

    return m_currentRatio.load(std::memory_order_relaxed);
}

} // namespace WinMidiSetup::Synchronization
