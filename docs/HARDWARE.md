# Hardware

Tested on **Samsung Galaxy Grand Prime+ / SM-G532F (`grandpplte`)**.

## SoC / memory

| Item | Value |
|---|---|
| SoC | MediaTek MT6737, 4× ARM Cortex-A53 (~1.4 GHz) |
| Architecture | ARMv7 (32-bit) — use armhf, not arm64 |
| RAM | 1.4 GB total |
| eMMC | 8 GB |
| Kernel | vendor 3.18.19 |
| GPU | Mali-T720 (no Linux DRM/blob; not usable) |

## What works from plain Linux

| Hardware | Interface | Status |
|---|---|---|
| Display 540×960 | `/dev/fb0` (32 bpp), backlight sysfs | Works; no fbcon/VT, custom drawing only |
| Touchscreen | `/dev/input/eventX` (`sec_touchscreen`, MT protocol B) | Works via evdev |
| Power/volume keys | evdev | Works |
| Battery / charger / fuel gauge | `/sys/class/power_supply/*` | Works |
| Temperature | `thermal_zone0..6` | Works |
| Vibrator | `/sys/class/timed_output/vibrator` | Works |
| Notification LED / torch | `/sys/class/leds/*` | Works |
| RTC | `/dev/rtc0` | Works |
| WiFi | `wlan0` via MT6620/6735 firmware | Works |
| SD card | `mmcblk1p1` | Works |
| USB storage / HID / audio | kernel drivers built in | Works (powered OTG hub recommended) |
| USB serial gadget | `/dev/ttyGS*` | Works |

## Partial / hard

| Hardware | Limitation |
|---|---|
| Audio | ALSA card exists, but routing/mixer is vendor-specific; USB audio is easier |
| Bluetooth | MTK `stpbt` vendor stack; BlueZ does not talk to it directly |
| GPS | MTK daemon required; `gpsd` cannot read it directly |
| Magnetometer / gyro / light | Not exposed through standard sysfs/input |
| Camera | MTK camera HAL only; no V4L2 |
| Modem / SIM / calls / SMS | Requires RIL + vendor firmware; not practical |

## Not usable

- GPU acceleration (no DRM)
- NFC, fingerprint, IR, FM radio
- USB Ethernet, USB webcam, USB Bluetooth dongles (kernel drivers not built)
- Hardware watchdog (`/dev/watchdog` absent)

## Power / thermals

- Battery acts as a small UPS.
- Idle power is low; screen backlight is the largest controllable consumer.
- No active cooling; sustained load can throttle around 45–50 °C.
