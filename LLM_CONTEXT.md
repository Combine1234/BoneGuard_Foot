# BoneGuard Foot — LLM handoff context

This file is the compact technical contract for an LLM or coding agent taking over the project.

## Goal

Read 11 FSR402 pressure sensors through a CD74HC4067 and a classic ESP32, stream relative pressure over USB serial, and render the values on the existing BoneGuard right-foot canvas.

The output is a relative pressure pattern (0–100%), not Newtons, not a force plate, and not a medical diagnosis.

## Repository map

- `firmware/BoneGuardESP32/BoneGuardESP32.ino`: Arduino ESP32 firmware.
- `web/BoneGuard-Sensor-Simulator.html`: self-contained BoneGuard UI with a Web Serial bridge injected into the outer standalone loader.
- `tools/Start-BoneGuard.ps1`: starts a localhost server and opens a Chromium browser.
- `tools/Start BoneGuard.cmd`: Windows double-click wrapper.
- `README.md`: human setup, wiring, calibration, and troubleshooting.

## Hardware contract

Classic ESP32 pin mapping:

| Role | ESP32 GPIO | CD74HC4067 |
|---|---:|---|
| Select bit 0 | 15 | S0 |
| Select bit 1 | 2 | S1 |
| Select bit 2 | 4 | S2 |
| Select bit 3 | 5 | S3 |
| Analog signal | 13 | SIG |

- CD74HC4067 VCC must be 3.3 V.
- CD74HC4067 EN must be tied to GND.
- All grounds must be common.
- Never drive the ESP32 ADC above 3.3 V.
- GPIO13 is ADC2 on a classic ESP32. Do not enable Wi-Fi while using this pin. Move SIG to ADC1 if Wi-Fi becomes a requirement.

## Channel-to-foot mapping

The order is a public protocol contract. Do not reorder it without changing both firmware and UI documentation.

| Array index | MUX channel | UI point id | Region |
|---:|---|---|---|
| 0 | C0 | `t1` | medial toe |
| 1 | C1 | `t2` | toe |
| 2 | C2 | `t3` | toe |
| 3 | C3 | `t4` | lateral toe |
| 4 | C4 | `m1` | medial midfoot |
| 5 | C5 | `m2` | midfoot |
| 6 | C6 | `m3` | midfoot |
| 7 | C7 | `m4` | lateral midfoot |
| 8 | C8 | `h1` | heel |
| 9 | C9 | `h2` | heel |
| 10 | C10 | `h3` | posterior heel |

## Firmware behavior

The firmware:

1. Sets S0–S3 from the channel index.
2. Waits for mux settling and discards the first ADC conversion.
3. Averages multiple ADC reads.
4. Captures a baseline at startup or after `ZERO`/`TARE`.
5. Removes a noise floor, scales ADC delta to 0–100%, and applies exponential smoothing.
6. Sends one newline-delimited JSON frame every 50 ms.

Important tuning constants:

- `kPressIncreasesAdc`
- `kAdcDeltaAtFullPressure`
- `kNoiseFloor`
- `kSmoothingAlpha`
- `kMuxSettleUs`

## Serial contract

Baud rate: `115200`.

Data frame:

```json
{"type":"boneguard","values":[0,0,9,0,0,0,0,0,0,0,0],"raw":[0,0,379,0,0,0,3492,159,4095,0,0],"baseline":[0,0,146,0,0,0,3473,138,4095,0,0]}
```

Requirements:

- `values`, `raw`, and `baseline` contain at least 11 numeric entries.
- Index `i` always means MUX channel `Ci`.
- Values used by the UI are clamped to 0–100.
- One JSON object is terminated by `\n`.
- The web bridge also accepts a plain CSV line with at least 11 numeric values as a fallback.

Commands accepted by firmware:

- `ZERO\n` or `TARE\n`: recapture baseline.
- `PING\n`: respond with a status packet containing `pong`.

## Web integration details

The HTML is a generated standalone bundle. Its outer loader unpacks an embedded template and re-executes the original inline script. The custom function `installBoneGuardSerialBridge()` is intentionally placed in the outer loader after original scripts execute.

The bridge:

- Locates `#cvInsole` and the original global `FSR`, `state`, `drawInsole`, and `recompute` bindings.
- Maps `packet.values[i]` to `state.insole[FSR[i].id]`.
- Rebinds `drawInsole` to draw persistent `C0`–`C10` labels under the original pressure points.
- Uses Web Serial with a CH9102 filter (`VID 0x1A86`, `PID 0x55D4`).
- Sends `ZERO\n` from the zero button.
- Exposes `window.BoneGuardSerial.feed(values, raw)` in the page's main world for manual integration testing.

Do not assume Web Serial works from `file://`. Serve the file from `http://127.0.0.1` using the provided launcher. A real user gesture is required for `navigator.serial.requestPort()`; automation cannot bypass the permission chooser.

## Build and run

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/BoneGuardESP32
arduino-cli upload -p COM3 --fqbn esp32:esp32:esp32 firmware/BoneGuardESP32
& '.\tools\Start-BoneGuard.ps1' -NoBrowser
```

For UI-only testing, open the localhost URL and call this from the page's main-world DevTools console:

```js
BoneGuardSerial.feed([10, 20, 30, 40, 15, 25, 35, 45, 50, 60, 70]);
```

## Validation and current bench note

Validated on 2026-07-16:

- Arduino IDE 2.3.7 / ESP32 core 3.3.10.
- ESP32-D0WD-V3 connected through CH9102 on COM3.
- Firmware compiled, uploaded, and emitted complete 11-channel JSON frames.
- The localhost page loaded without console errors and displayed the serial panel and channel labels.

One no-load bench snapshot contained multiple ADC rails and C8 at 4095. Treat this as a sensor circuit/load-state observation, not a protocol problem. Check EN/GND, the voltage divider, and each sensor response before changing firmware scaling.

## Safe change checklist

1. Preserve the channel order or update firmware, web mapping, README, and this file together.
2. Keep ADC voltage at or below 3.3 V.
3. Keep Wi-Fi disabled while SIG is on GPIO13/ADC2.
4. Compile firmware after changes.
5. Confirm every emitted array has 11 entries.
6. Serve the UI from localhost and check browser console errors.
7. Test `ZERO` with all load removed.
8. Never claim Newtons without a measured calibration curve.
