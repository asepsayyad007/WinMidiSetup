# Bluetooth Audio Synchronization & Latency Compensation Guide

## 1. Physical Hardware Latency Overview

When routing audio simultaneously across physically heterogeneous devices, inherent hardware latency differences exist:

| Device Type | Typical Physical Latency | Primary Latency Sources |
|---|---|---|
| **Motherboard 3.5mm / Line Out** | 5 – 15 ms | DAC buffer, analog output stage |
| **USB DAC / Audio Interface** | 8 – 25 ms | USB packet frames, ASIO/WASAPI buffer |
| **HDMI / DisplayPort TV** | 40 – 120 ms | HDMI audio packetization, TV video-audio sync DSP |
| **Bluetooth aptX Low Latency** | 35 – 50 ms | Codec compression, RF frame transmission |
| **Bluetooth A2DP (SBC / AAC)** | 120 – 250 ms | Windows audio stack buffer, A2DP encoder, RF retransmission, headphone DSP buffer |

Without latency compensation, playing audio through both an HDMI TV (50ms) and Bluetooth speaker (180ms) results in a noticeable 130ms acoustic echo.

---

## 2. WinMidiSetup Latency Compensation Architecture

WinMidiSetup provides **Per-Device Latency Delay Buffers**:
- The fastest device in your setup receives a compensating delay to match the slowest device.
- Example:
  - **Bluetooth Headphones (Slowest)**: Delay = `0 ms` (inherent 180 ms latency)
  - **HDMI TV**: Delay = `+130 ms` (50 ms hardware + 130 ms buffer = 180 ms total)
  - **USB DAC / Speakers**: Delay = `+160 ms` (20 ms hardware + 160 ms buffer = 180 ms total)

---

## 3. Calibration Instructions

1. Open **WinMidiSetup**.
2. Select **Source: Test Tone Generator** in the header.
3. Set Tone Mode to **Sync Pulses (1s)**.
4. Click **Start Routing**. You will hear a periodic 10ms click once per second across all active speakers/headphones.
5. If you hear double-clicks (echo):
   - Leave the highest latency device (Bluetooth) at `0 ms`.
   - Gradually increase the delay slider on your faster devices (TV / Speakers) until the clicks merge into a single crisp pulse.
6. Switch back to **Source: System Audio (Loopback)** to enjoy synchronized multi-room playback!
7. Click **Save** in the Profile bar to persist your calibrated delays.

---

## 4. Important Real-World Constraints

> [!NOTE]
> Bluetooth audio latency is variable due to:
> - RF interference causing Bluetooth packet retransmissions.
> - Windows dynamic A2DP bitpool adjustments.
> - Internal power management on battery-operated speakers.
>
> WinMidiSetup provides best-effort latency compensation and continuous clock drift correction ($\pm 500\text{ PPM}$), but physical wireless characteristics remain subject to Bluetooth hardware limitations.
