# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [1.0.0] - 2026-08-25

### Verified Operating Modes
- **Dual-Device Simultaneous Output**: Verified rock-solid simultaneous playback across **PC Speakers + 1 Bluetooth Device** (or PC Speakers + USB DAC / TV HDMI).
- **Multi-Bluetooth Note**: Streaming to 2+ Bluetooth headphones concurrently requires multi-radio Bluetooth hardware (e.g. secondary USB Bluetooth adapter) due to standard Windows single-radio A2DP transceiver bandwidth limits.

### Added
- **Native Windows Audio Multi-Output Device Router**: Complete aggregation and simultaneous multi-device distribution replicating macOS Audio MIDI Setup Aggregate Device functionality.
- **Low-Latency WASAPI Pipeline**:
  - `WASAPILoopbackSource`: Real-time uncompressed loopback capture from default Windows playback endpoint.
  - `WASAPIRenderer`: Hardware-adapted rendering pipeline supporting shared mode, dynamic buffer sizing, and background auto-recovery.
  - `AudioRouter`: Multi-threaded distribution engine with MMCSS Pro Audio scheduler and 1ms kernel timer resolution.
- **Signal Processing & Synchronization**:
  - `AudioResampler`: 4-point Cubic Hermite polynomial interpolation supporting dynamic drift modulation and fast 1:1 bit-perfect pass-through.
  - `DelayBuffer`: Sample-accurate delay line with dynamic time modulation for sub-millisecond acoustic speaker alignment.
  - `FormatConverter`: Multi-format translation (Float32, Int16, Int24, Int32) and ITU-R BS.775-1 surround to stereo downmixing.
  - `ClockDriftEstimator`: Proportional-Integral (PI) closed-loop drift estimator.
- **Hardware Integration & Diagnostics**:
  - `DeviceEnumerator`: Dynamic endpoint inspection and hot-plug notifications (`IMMNotificationClient`).
  - Automatic reconnection handling for Bluetooth A2DP sleep states and device power cycling.
  - `Logger`: Real-time timestamped file logging with immediate disk flush and Structured Exception Handling (SEH) crash diagnostics.
- **Modern Fluent Dark GUI**:
  - Win32 GDI double-buffered canvas with custom 60 FPS live stereo peak/RMS VU meters.
  - System Tray integration with minimize-to-tray and quick start/stop control.
  - Profile Manager for instant JSON persistence of custom room/device presets.
- **Automated Test Suite**:
  - 5 comprehensive test suites covering Resamplers, Lock-free Ring Buffers, Format Converters, Delay Lines, and Profile Managers (`WinMidiSetupTests.exe`).

---

### Fixed
- Fixed WASAPI Loopback `AUDCLNT_STREAMFLAGS_EVENTCALLBACK` incompatibility by establishing timer-driven polling architecture.
- Resolved zero-padding buffer chopping in loopback capture to eliminate buzzing, clicking, and distortion.
- Fixed MSVC STL string iterator debug assertion in crash reporting handler.
- Fixed 15.6ms Windows OS thread scheduling quantum delays via `timeBeginPeriod(1)`.
