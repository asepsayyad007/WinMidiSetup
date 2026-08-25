# WinMidiSetup: Audio Architecture & Technical Specification

## 1. Overview

**WinMidiSetup** brings macOS Audio MIDI Setup's **Aggregate & Multi-Output Device** functionality natively to Windows 10 and 11 (x64). It allows users to combine multiple distinct physical and virtual audio playback endpoints (e.g. HDMI/DisplayPort TV audio, Bluetooth speakers, Bluetooth headphones, USB DACs, motherboard 3.5mm jacks) into a single unified multi-output system.

---

## 2. Core Audio Pipeline

```text
┌────────────────────────────────────────────────────────┐
│                   Windows Audio Source                 │
│  (WASAPI Loopback Capture / Process Loopback / Tone)   │
└───────────────────────────┬────────────────────────────┘
                            │ (32-bit Float, 48kHz Stereo)
┌───────────────────────────▼────────────────────────────┐
│                    Audio Router Engine                 │
│  - Master Volume & Mute                                │
│  - Master Peak / RMS Metering                          │
└───────┬───────────────────┬────────────────────┬───────┘
        │                   │                    │
┌───────▼────────┐  ┌───────▼────────┐   ┌───────▼────────┐
│ Output Channel │  │ Output Channel │   │ Output Channel │
│  (HDMI / TV)   │  │  (Bluetooth)   │   │  (Headphones)  │
├────────────────┤  ├────────────────┤   ├────────────────┤
│ Delay Buffer   │  │ Delay Buffer   │   │ Delay Buffer   │
│ (0 - 2000 ms)  │  │ (0 - 2000 ms)  │   │ (0 - 2000 ms)  │
├────────────────┤  ├────────────────┤   ├────────────────┤
│ Resampler &    │  │ Resampler &    │   │ Resampler &    │
│ Drift Feedback │  │ Drift Feedback │   │ Drift Feedback │
├────────────────┤  ├────────────────┤   ├────────────────┤
│ SPSC RingBuf   │  │ SPSC RingBuf   │   │ SPSC RingBuf   │
├────────────────┤  ├────────────────┤   ├────────────────┤
│ Format Convert │  │ Format Convert │   │ Format Convert │
│ (PCM/Float/Ch) │  │ (PCM/Float/Ch) │   │ (PCM/Float/Ch) │
├────────────────┤  ├────────────────┤   ├────────────────┤
│ WASAPI Render  │  │ WASAPI Render  │   │ WASAPI Render  │
│ (Event-Driven) │  │ (Event-Driven) │   │ (Event-Driven) │
└───────┬────────┘  └───────┬────────┘   └───────┬────────┘
        ▼                   ▼                    ▼
     HDMI TV        Bluetooth Speaker    Bluetooth Headset
```

---

## 3. Key Subsystems

### 3.1 Lock-Free Distribution (`RingBufferFloat`)
- Each output endpoint is decoupled from the master distribution thread via a lock-free Single-Producer Single-Consumer (SPSC) circular buffer.
- Real-time rendering threads never block on mutexes, preventing priority inversion.
- Cache-line aligned read and write atomic counters (`alignas(64)`).

### 3.2 Latency Delay Compensation (`DelayBuffer`)
- Accommodates hardware latency discrepancies between fast outputs (e.g. HDMI/USB DAC: 10–30ms) and high-latency outputs (e.g. Bluetooth A2DP: 100–250ms).
- Sample-accurate circular buffer storing up to 2000 ms of history.
- Exponential parameter smoothing eliminates audio clicks when adjusting delay sliders on the fly.

### 3.3 Dynamic Clock Drift Compensation (`ClockDriftEstimator` & `AudioResampler`)
- Physical audio devices have slightly differing crystal clock oscillators (e.g., 48,000.1 Hz vs 47,999.8 Hz).
- A Proportional-Integral (PI) feedback loop monitors buffer fill levels and dynamically modulates the Hermite fractional resampler speed ratio ($\pm 500\text{ PPM}$).
- Prevents buffer underruns and buffer overruns during 24+ hour continuous playback without audible pitch warping.

### 3.4 Event-Driven WASAPI Rendering (`WASAPIRenderer`)
- Utilizes `AUDCLNT_STREAMFLAGS_EVENTCALLBACK` with MMCSS `Pro Audio` thread scheduling.
- Auto-recovery logic handles `AUDCLNT_E_DEVICE_INVALIDATED` and `AUDCLNT_E_RESOURCES_INVALIDATED`, periodically retrying and seamlessly resuming audio when disconnected devices (like Bluetooth headphones) reconnect.

### 3.5 Virtual Audio Source Architecture
- **System-Wide Loopback Mode**: Captures default Windows render endpoint via `AUDCLNT_STREAMFLAGS_LOOPBACK` in pure user mode with zero third-party kernel drivers.
- **Process Loopback Mode**: Leverages Windows 10/11 process loopback (`AUDIOCLIENT_PROCESS_LOOPBACK_PARAMS`).
- **Test Tone Generator**: Built-in 1kHz sine, alternating channels, pink noise, and 1-second sync calibration pulses.
