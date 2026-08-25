<div align="center">

# 🎛️ WinMidiSetup
### Native Windows Multi-Output Audio Router & Aggregate Device Engine

[![Windows](https://img.shields.io/badge/Platform-Windows%2010%20%7C%2011%20(x64)-0078D6?style=flat&logo=windows)](https://microsoft.com/windows)
[![C++20](https://img.shields.io/badge/Language-C%2B%2B20-00599C?style=flat&logo=c%2B%2B)](https://en.cppreference.com/w/cpp/20)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL%203.0-blue.svg)](LICENSE)
[![Build Status](https://img.shields.io/badge/Build-Passing-success)](CMakeLists.txt)
[![Architecture](https://img.shields.io/badge/Audio%20Stack-WASAPI%20%7C%20MMCSS-purple)](#architecture)

*Simultaneously stream synchronized, bit-perfect Windows audio to multiple playback endpoints — PC Speakers, Bluetooth Headphones, HDMI/TV, USB DACs, and Virtual Audio Interfaces.*

[Features](#-key-features) • [Architecture](#-architecture) • [Quick Start](#-quick-start) • [Building from Source](#-building-from-source) • [Usage Guide](#-usage-guide) • [Troubleshooting](#-troubleshooting) • [License](#-license)

</div>

---

## 📖 Overview

**WinMidiSetup** brings the beloved aggregate / multi-output audio device functionality from macOS *Audio MIDI Setup* to the Windows ecosystem natively. 

Built entirely in modern **C++20** with low-level **WASAPI (Windows Audio Session API)**, **MMCSS Pro Audio Thread Scheduling**, and lock-free SPSC circular buffers, WinMidiSetup routes and synchronizes audio across arbitrary combinations of output devices with sub-millisecond precision, hardware clock drift compensation, and studio-grade audio fidelity.

```
                  ┌──────────────────────────────┐
                  │    Windows System Audio      │
                  │  (YouTube, Spotify, Games)   │
                  └──────────────┬───────────────┘
                                 │
                                 ▼
                 ┌────────────────────────────────┐
                 │    WASAPI Loopback Capture     │
                 │   (Uncompressed 48 kHz / 32b)  │
                 └───────────────┬────────────────┘
                                 │
                                 ▼
                 ┌────────────────────────────────┐
                 │    WinMidiSetup Audio Core     │
                 │  - MMCSS Pro Audio Scheduler   │
                 │  - 1 ms High-Precision Clock   │
                 │  - Sample-Accurate Delay Lines │
                 │  - Lock-Free SPSC Ring Buffers │
                 └───────┬───────────────┬────────┘
                         │               │
         ┌───────────────┴────┐     ┌────┴────────────────┐
         │                    │     │                     │
         ▼                    ▼     ▼                     ▼
┌──────────────────┐ ┌────────────┐ ┌─────────────┐ ┌──────────────────┐
│  Realtek Audio   │ │  Bluetooth │ │  Bluetooth  │ │  HDMI / TV / DAC │
│ (Motherboard SP) │ │ (Headphones│ │ (USB Dongle)│ │  (Digital Out)   │
└──────────────────┘ └────────────┘ └─────────────┘ └──────────────────┘
```

---

> [!NOTE]
> **Current Operating Status**:
> Currently verified and working stably with **2 devices simultaneously** — **PC Speakers + 1 Bluetooth Device** (or PC Speakers + USB DAC / TV HDMI).
> 
> *Note: Standard PC internal Bluetooth chips support 1 active high-quality Bluetooth A2DP stream at a time. To stream to 2 Bluetooth headphones at the same time, plug in an additional USB Bluetooth dongle.*

---

## ✨ Key Features

- **Simultaneous Multi-Device Playback**: Stream the exact same audio stream to PC speakers and Bluetooth headphones / USB DACs / TV displays at once.
- **Bit-Perfect 1:1 Direct Audio Stream**: Zero polynomial distortion or artifacts when devices match standard 48 kHz sample rates.
- **Dynamic Clock Drift Compensation**: Closed-loop Proportional-Integral (PI) clock synchronization prevents drift and buffer starvation between disparate hardware clocks.
- **Sub-Millisecond Acoustic Delay Alignment**: Fine-tune per-device delay buffers ($0 - 500\text{ ms}$) to synchronize Bluetooth latency with zero-latency wired speakers.
- **Zero-Dependency Modern Dark UI**: Custom double-buffered GDI interface featuring 60 FPS live stereo peak/RMS VU meters.
- **System Tray Integration**: Background operation with quick start/stop control and minimize-to-tray capability.
- **Auto-Recovery & Hot-Plug Engine**: Seamless background auto-reconnection when Bluetooth headphones wake from sleep or reconnect.
- **Diagnostic Logging Subsystem**: Timestamped execution logs with immediate disk flush and Structured Exception Handling (SEH) crash diagnostics.

---

## 🏗 Architecture

WinMidiSetup is engineered as a zero-garbage-collection, multi-threaded real-time audio pipeline:

| Module | Implementation | Description |
| :--- | :--- | :--- |
| **Capture Pipeline** | [`WASAPILoopbackSource.cpp`](src/Audio/WASAPILoopbackSource.cpp) | Ultra-low-latency timer-driven loopback capture from default audio endpoint. |
| **Render Client** | [`WASAPIRenderer.cpp`](src/Audio/WASAPIRenderer.cpp) | Direct hardware WASAPI shared client with automatic format adaptation and silence pre-roll. |
| **Router Engine** | [`AudioRouter.cpp`](src/Audio/AudioRouter.cpp) | MMCSS *Pro Audio* scheduled audio distribution thread running at 1 ms kernel precision. |
| **Format Adaptation**| [`FormatConverter.cpp`](src/Audio/FormatConverter.cpp) | Converts between Float32, PCM16, PCM24, PCM32, and ITU-R BS.775-1 surround downmixing. |
| **Delay Lines** | [`DelayBuffer.cpp`](src/Synchronization/DelayBuffer.cpp) | Ring-buffered sample delay line with smooth interpolation to prevent audio clicks. |
| **Resampling** | [`AudioResampler.cpp`](src/Synchronization/AudioResampler.cpp) | 4-point Cubic Hermite polynomial resampler for arbitrary sample rate conversion. |

---

## 🚀 Quick Start

### 1. Download or Build
Run `WinMidiSetup.exe` from the latest GitHub release or build from source.

### 2. Configure Windows Audio
1. In the Windows taskbar sound menu, set your default output to **`Speakers (Voice Changer Virtual Audio Device)`** or your primary virtual bridge endpoint.
2. Open **WinMidiSetup**:
   - **Source**: Select `Source: System Audio (Loopback)`.
   - **Outputs**: Check `☑` the physical output devices you want to play through (e.g. `Speakers (Realtek Audio)` and `Headphones (Bluetooth)`).
3. Click **`▶ START ROUTING`**.
4. Play any media (YouTube, Spotify, games) and enjoy simultaneous synchronized multi-output sound!

---

## 🛠 Building from Source

### Prerequisites
- **Windows 10 / 11 (64-bit)**
- **Visual Studio 2022** (MSVC v143+) with C++ Desktop Development workload
- **CMake 3.20+**

### Command-Line Build
```powershell
# Clone repository
git clone https://github.com/asepsayyad007/WinMidiSetup.git
cd WinMidiSetup

# Configure CMake
cmake -B build -S .

# Compile optimized binaries
cmake --build build --config Release

# Run automated test suite
.\build\WinMidiSetupTests.exe
```

---

## 🧪 Automated Testing

WinMidiSetup includes a comprehensive automated test suite verifying signal processing correctness:

```powershell
.\build\WinMidiSetupTests.exe
```

```text
======================================================================
  WinMidiSetup Automated Unit Test Suite
======================================================================
[TEST] AudioResampler tests PASSED!
[TEST] RingBufferFloat tests PASSED!
[TEST] FormatConverter tests PASSED!
[TEST] DelayBuffer tests PASSED!
[TEST] ProfileManager tests PASSED!
======================================================================
  ALL AUTOMATED UNIT TESTS PASSED SUCCESSFULLY! (100% SUCCESS)
======================================================================
```

---

## 🔍 Troubleshooting & Bluetooth Multi-Device Guide

### Simultaneous Dual Bluetooth Headphones on Windows
Standard PC Bluetooth chips (Intel/Realtek Bluetooth 4.x/5.0/5.1) feature **one physical A2DP transceiver channel**. When Windows opens an active high-bitrate A2DP stream to Device 1, the driver reserves the radio antenna.

**Solutions for Multi-Bluetooth Setup**:
1. **USB Bluetooth Dongle (Recommended)**: Plug in a secondary $5 USB Bluetooth dongle to give Windows two independent Bluetooth radios. Connect Headphone 1 to Radio 1 and Headphone 2 to Radio 2. WinMidiSetup will route uncompressed 48 kHz audio to both simultaneously!
2. **Disable Handsfree Telephony on AirPods**: Press <kbd>Win</kbd> + <kbd>R</kbd> $\to$ `control printers` $\to$ Right-click *AirPods Pro* $\to$ *Properties* $\to$ *Services* $\to$ Uncheck *Handsfree Telephony* $\to$ Apply.

---

## 📜 License

This project is licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see the [LICENSE](LICENSE) file for details.

```text
WinMidiSetup - Native Windows Multi-Output Audio Router
Copyright (C) 2026 Asep Sayyad and Contributors
Licensed under the GNU General Public License, Version 3.0.
```
