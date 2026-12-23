# Hardware guide

## Parts

| Part | Use |
|:---|:---|
| ESP32 Dev Module × 3 | Gateway and two SOS nodes |
| Push button × 2 | SOS control |
| MPU-6050 | Fall detection |
| NEO-6M GPS | Position (enabled in the node 2 sketch) |
| LED with 220 Ω resistor | Optional external indicator |

## Node wiring

| Signal | ESP32 pin |
|:---|:---|
| Button (to GND) | GPIO4 |
| Onboard LED | GPIO2 |
| External LED | GPIO25 |
| GPS TX → ESP32 RX2 | GPIO16 |
| GPS RX → ESP32 TX2 | GPIO17 |
| MPU-6050 SDA | GPIO21 |
| MPU-6050 SCL | GPIO22 |
| MPU-6050 VCC / GND | 3V3 / GND |

## Flashing

Select **ESP32 Dev Module** in the Arduino IDE and upload each sketch in `firmware/`.

Before flashing, set:

- `GW_LAT`, `GW_LON` in the gateway sketch.
- `FALLBACK_LAT`, `FALLBACK_LON` and the `P_*` profile fields in each node sketch.

Profile values in this repository are placeholders.

## Controls

| Node state | Input | Result |
|:---|:---|:---|
| Idle | Hold 3 s | Arm SOS |
| Countdown (10 s) | Hold 2 s | Cancel; nothing is sent |
| Active | 1 / 2 / 3 clicks | Medical / trapped / food and water |
| Active | Hold 2 s | Cancel the SOS |

## Fall detection

Total acceleration magnitude is sampled about every 2 ms, so sensor orientation does not affect the result.

| Parameter | Value in firmware |
|:---|:---|
| Free-fall threshold `FF_G` | below 0.60 g |
| Minimum free-fall time `FF_MIN_MS` | 30 ms |
| Impact threshold `IMPACT_G` | 1.8 g or more |
| Impact window | 400 ms |
| Lockout after power-up or cancel | 5 s |

These values have not been validated against a fall dataset.

## Current firmware behaviour

- Battery level is reported as a fixed 100 %.
- A detected fall arms the same SOS as the button and is sent with cause `medical`.
- With `USE_GW_POSITION 1`, the gateway places nodes at fixed offsets from its own position. Node 2 is exempt when it reports a valid GPS fix.
