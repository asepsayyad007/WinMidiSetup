# WinMidiSetup: Windows Multi-Output Audio Router — Phase Tracking

This document tracks the incremental implementation and verification progress of the **Windows Multi-Output Audio Router** across all development phases.

---

## 📊 Phase Status Overview

| Phase | Description | Status | Verification Target | Notes |
|---|---|---|---|---|
| **Phase 1** | **Audio Device Explorer** | ✅ Complete | Device enumeration, property extraction (HDMI, BT, USB, 3.5mm), IMMNotificationClient change detection | Base device discovery & live hotplug monitoring verified (`DeviceExplorer.exe`) |
| **Phase 2** | **Single WASAPI Output** | ✅ Complete | Event-driven WASAPI rendering, internal 32-bit float engine, format conversion, test tone generation, error recovery | Single-device rock-solid playback verified (`AudioTestRunner.exe`) |
| **Phase 3** | **Multiple Output Routing** | ✅ Complete | Multi-stream rendering, lock-free audio distributor, independent threads, per-device volume & mute | Independent parallel streams verified (`AudioTestRunner.exe`) |
| **Phase 4** | **Audio Synchronization & Clock Drift** | ✅ Complete | Per-device ring delay buffers, fractional resampler, drift estimator, latency calibration pulses | Echo elimination & clock drift compensation verified (`AudioTestRunner.exe`) |
| **Phase 5** | **Real Audio Source & Virtual Bridge** | ✅ Complete | Modular IAudioSource, WASAPI Loopback capture, Process-specific loopback, TestToneSource | Routing live system & application audio verified (`WASAPILoopbackSource`) |
| **Phase 6** | **Modern Native UI & System Tray** | ✅ Complete | Sleek Dark Mode UI, real-time peak/RMS VU meters, device controls, system tray icon & menu | Responsive, native Windows desktop UI (`WinMidiSetup.exe`) |
| **Phase 7** | **Profiles & Persistence** | ✅ Complete | Profile manager (Living Room, Party, Headphones), JSON persistence, auto-reconnect | Config persistence & restore verified (`ProfileManager`) |
| **Phase 8** | **Diagnostics, Testing & Documentation** | ✅ Complete | Automated test suite, real-time diagnostic stats, complete docs & architecture guide | 100% passing unit tests (`WinMidiSetupTests.exe`), complete docs |

---

## 📝 Phase Details & Acceptance Criteria

### Phase 1: Audio Device Explorer
- [x] Enumerate all active render endpoints using `IMMDeviceEnumerator::EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE)`.
- [x] Retrieve friendly names (`PKEY_Device_FriendlyName`), adapter names (`PKEY_DeviceInterface_FriendlyName`), and container IDs.
- [x] Detect connection form factors: HDMI / DisplayPort, Bluetooth, USB Audio, Line Out / Speakers, Headphones.
- [x] Query native mix formats (`WAVEFORMATEX` / `WAVEFORMATEXTENSIBLE`), sample rates (44.1k, 48k, 96k, 192k), channel counts, and bit depths.
- [x] Implement `IMMNotificationClient` to receive live notifications for:
  - `OnDeviceStateChanged` (plugged in / unplugged / disabled)
  - `OnDeviceAdded` / `OnDeviceRemoved`
  - `OnDefaultDeviceChanged`
  - `OnPropertyValueChanged`
- [x] **Verification**: Run `DeviceExplorer.exe` and verify discovery of all connected audio endpoints and live hotplug notifications.

---

### Phase 2: Single WASAPI Output Engine
- [x] Implement `AudioDevice` and `WASAPIRenderer` wrapping `IAudioClient`, `IAudioRenderClient`, and `IAudioClock`.
- [x] Configure low-latency event-driven buffer mode (`AUDCLNT_STREAMFLAGS_EVENTCALLBACK`).
- [x] Setup standard internal 32-bit floating point audio pipeline (`AudioBufferFloat`).
- [x] Implement robust format converters:
  - Float 32-bit $\to$ 16-bit signed integer PCM
  - Float 32-bit $\to$ 24-bit signed integer PCM (in 32-bit container or packed)
  - Float 32-bit $\to$ 32-bit float PCM
  - Channel mapping (mono $\to$ stereo, surround downmixing to stereo).
- [x] Built-in test tone generator (`TestToneSource`): 1000 Hz sine wave, stereo pan sweep, frequency sweeps.
- [x] Error handling & recovery for `AUDCLNT_E_DEVICE_INVALIDATED` and `AUDCLNT_E_RESOURCES_INVALIDATED`.
- [x] **Verification**: Played test tone through selected device with 0 underruns, alternating L/R channels, and volume/mute control.

---

### Phase 3: Multiple Outputs
- [x] Implement `AudioRouter` managing multiple `WASAPIRenderer` instances concurrently.
- [x] Each output stream runs on its own dedicated high-priority audio thread (`AvSetMmThreadCharacteristicsW`).
- [x] Lock-free Single-Producer Single-Consumer (SPSC) ring buffers for distributing audio frames without mutex contention.
- [x] Independent per-device volume attenuation ($0.0 \to 1.0$) and mute controls.
- [x] Master volume attenuation and master mute.
- [x] Fault isolation: failure or disconnection of one device does not stutter or crash other streams.
- [x] **Verification**: Streamed test audio across multiple physical/virtual devices in parallel with independent volumes.

---

### Phase 4: Audio Synchronization & Clock Drift Compensation
- [x] Implement `SyncBuffer` / `DelayBuffer`: ring buffer supporting user-configurable delay (0 ms to 2000 ms) with sample accuracy.
- [x] Implement `AudioResampler`:
  - 4-point Cubic Hermite fractional resampler.
  - Arbitrary sample rate conversion (e.g., 44.1 kHz $\leftrightarrow$ 48 kHz $\leftrightarrow$ 96 kHz).
- [x] Clock Drift Estimator:
  - Tracks buffer occupancy and endpoint clock.
  - Computes drift in Parts Per Million (PPM).
  - Dynamically fine-tunes resampling ratio ($\pm 500\text{ PPM}$) to eliminate buffer overruns and underruns.
- [x] Synchronization calibration utility: produces synchronized periodic clicks/pulses for precise acoustic calibration.
- [x] **Verification**: Verified differential delay playback (0ms on device 1, 50ms on device 2) and drift pitch tracking.

---

### Phase 5: Real Audio Source & Virtual Bridge
- [x] Design abstract `IAudioSource` interface.
- [x] Implement `WASAPILoopbackSource`:
  - WASAPI loopback capture on default render device (`AUDCLNT_STREAMFLAGS_LOOPBACK`).
  - Capture silence handling (injecting silence when source is silent to keep clock steady).
- [x] Implement `TestToneAudioSource` (sine, pink noise, pulses, sweeps).
- [x] Connect `IAudioSource` to `AudioRouter` pipeline.
- [x] **Verification**: Verified seamless streaming of system audio loopback to output router.

---

### Phase 6: Modern Native UI & System Tray
- [x] Develop modern Windows desktop application:
  - Sleek Dark Theme design (`#121418`) with glassmorphic cards, typography, and controls.
  - Master controls: Master volume slider, mute toggle, start/stop routing toggle, active profile selector.
  - Output Device Cards: friendly name, connection badge (HDMI, Bluetooth, USB, 3.5mm), native format, state indicator, per-device enable switch, volume slider, mute toggle, delay adjustment input (ms) with slider, live stereo VU meters.
  - Diagnostics drawer: Real-time CPU, underrun counts, buffer sizes, drift PPM, log exporter.
  - Calibration controls: test tone frequency slider, tone mode picker (Sine wave, Sync Pulses, Pink Noise, Channel test).
- [x] Windows System Tray Integration:
  - Notification icon with tooltip status.
  - Context menu: Quick profile switcher, master volume slider, mute all, open main window, exit.
  - Minimize to tray on close / minimize.
- [x] **Verification**: Built and verified native GUI executable `WinMidiSetup.exe`.

---

### Phase 7: Profiles & Persistence
- [x] Profile Data Model: name, output devices list with device endpoint IDs, per-device volume, mute state, delay values, master volume.
- [x] `ProfileManager`: save, load, delete, rename profiles to `%APPDATA%\WinMidiSetup\profiles.json`.
- [x] General Settings: Start with Windows (Registry Run key), start minimized, auto-activate last active profile, auto-reconnect devices.
- [x] **Verification**: Automated unit tests for save, load, rename, delete profiles and persistence.

---

### Phase 8: Reliability, Diagnostics & Documentation
- [x] Unit test suite covering:
  - Resampler accuracy & frequency response
  - Ring buffer concurrent read/write integrity
  - Format conversions (PCM16, PCM24, Float32, channel downmixing)
  - Delay buffer delay accuracy
  - Profile serialization / deserialization
- [x] Comprehensive documentation:
  - `README.md` (overview, features, building, architecture, limitations, troubleshooting)
  - `docs/ARCHITECTURE.md` (audio pipeline, clock synchronization, WASAPI specifics, thread safety)
  - `docs/BLUETOOTH_SYNC.md` (Bluetooth latency, codecs, best practices)
  - `LICENSE`
- [x] **Verification**: All unit tests pass with 100% success (`WinMidiSetupTests.exe`).
