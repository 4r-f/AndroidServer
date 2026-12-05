# AndroidServer

A minimal, Android-free Linux server running on a **Samsung Galaxy Grand Prime+ (SM-G532F)**.

This is not a chroot and not a “Linux app” on top of Android. The stock kernel boots a custom initramfs, the root filesystem lives on the internal eMMC, and the Android framework is not running at all. No Zygote, no `system_server`, no Java heap, no background Android services.

The result is a small, quiet, low-power server with a touch dashboard, a real terminal, a web file manager and battery protection.

## Performance

Measured on the target device, with WiFi, SSH, the dashboard, Filebrowser and the battery guard all running:

| Metric | Measured |
|---|---|
| Total RAM used | **~50–60 MB** |
| Dashboard (Qt5) | **~19 MB RSS** |
| Filebrowser (web UI) | **~13 MB RSS** |
| CPU at idle | **0–7 %** across 4 cores |
| Free RAM | ~1.3 GB of 1.4 GB |
| Root filesystem | eMMC, ~2.8 GB free |
| Boot | directly from eMMC; SD card optional |

For comparison, the stock Android system on this device consumes most of the 1.5 GB budget before any user application starts. Here, the full server UI, terminal, web file manager and charge controller fit in a small fraction of that.

The device also has a built-in battery, so it behaves like a small UPS: a power cut does not immediately kill the server.

## Features

- **Full PTY terminal** — QTermWidget + bash, live output, no timeout, `apk`, `top`, `nano`, colors, scrollback, on-screen keyboard, `Ctrl+C`.
- **Touch dashboard** — Qt5 Widgets on `linuxfb`; 540×960; status, services, network, storage, power and terminal pages.
- **Web file manager** — Filebrowser on port 8080; browse the whole filesystem, upload/download, edit, rename.
- **Battery protection** — stops charging at 80 %, resumes at 75 %, temperature cut-off, dashboard toggle and logs.
- **Service control** — start/stop/restart SSH, WiFi, dashboard, Filebrowser, cron; optional lighttpd/mosquitto.
- **Low-level boot** — vendor kernel 3.18 + custom initramfs; only the ramdisk is replaced.
- **Safety nets** — SD fallback rootfs, custom recovery partition, stock boot backup path.
- **English UI and documentation** — no translation layer, no extra runtime.

## Hardware and OS

| Item | Value |
|---|---|
| SoC | MediaTek MT6737, 4× Cortex-A53 ~1.4 GHz |
| Architecture | ARMv7 (32-bit), armhf userspace |
| RAM | 1.4 GB |
| Storage | 8 GB eMMC + microSD |
| Display | 540×960, capacitive multitouch |
| Kernel | vendor 3.18.19 |
| Rootfs | Alpine Linux 3.20, armhf |
| Init | BusyBox + `/etc/rc.minimal` |
| UI | Qt5 Widgets + `linuxfb` + evdev touch |

The stock kernel and DTB are preserved. The boot image is repacked with a new ramdisk only; kernel, DTB, addresses, page size and cmdline are verified unchanged.

## Architecture

```text
Boot ROM / LK
  └─ boot partition (p14): vendor kernel + custom initramfs
       ├─ primary:  /dev/mmcblk0p29 (ext4) → /
       └─ fallback: SD card alpine.ext4 (loop) → /
            └─ switch_root → /sbin/init → /etc/rc.minimal
                 ├─ /system (p26, read-only): WiFi firmware and binaries
                 ├─ /efs (p10): modem/NV data
                 ├─ wpa_supplicant + static IP
                 ├─ dropbear supervisor (SSH)
                 ├─ panel supervisor (Qt dashboard)
                 ├─ filebrowser supervisor (web UI)
                 └─ battery-guard supervisor
```

Detailed partition map and design: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Installation

Everything needed is in the repository:

- [docs/INSTALL.md](docs/INSTALL.md) — step-by-step build and flash instructions
- [docs/RECOVERY.md](docs/RECOVERY.md) — backups, recovery mode, rollback
- [docs/BATTERY.md](docs/BATTERY.md) — charge protection
- [docs/WEBUI.md](docs/WEBUI.md) — Filebrowser setup
- [docs/HARDWARE.md](docs/HARDWARE.md) — hardware status and limitations
- [src/](src/) — panel, initramfs, boot repack, rootfs and service scripts
- [config/](config/) — example network and WiFi configuration

Short version:

1. Back up boot, recovery, EFS and nvram from your own device.
2. Extract an Alpine armhf rootfs and run `src/rootfs/build_rootfs.py` with your SSH key, WiFi and network settings.
3. Build the initramfs with `src/initramfs/build_initramfs.py`.
4. Repack your stock boot image with `src/boot/repack_boot.py`; verify it with `verify_repack.py`.
5. Format the eMMC `userdata` partition as ext4 with kernel-3.18-compatible features and extract the rootfs.
6. Flash the new boot image, boot, and install the dashboard/services as described in [docs/INSTALL.md](docs/INSTALL.md).

> This is device-specific work. Do not flash an image built for another model. Keep the SD fallback and stock boot backup intact.

## Configuration

| File | Purpose |
|---|---|
| `/etc/network.conf` | static IP, gateway, DNS, optional WiFi MAC |
| `/etc/wpa_supplicant/wpa_supplicant.conf` | WiFi SSID/PSK |
| `/etc/battery-guard.conf` | charge stop/resume percentages and temperature limits |
| `/etc/filebrowser/filebrowser.db` | Filebrowser users and settings |

Example files are in [config/](config/) and [src/scripts/](src/scripts/).

## What works, what does not

| Works | Does not / hard |
|---|---|
| SSH, MQTT, DNS, small web server, rsync, cron | Docker/Kubernetes — no pid/net namespaces, no mounted cgroups |
| WireGuard (ChaCha20 ~99 MB/s) | AES-heavy VPN/TLS at high throughput (~28 MB/s, no AES instructions) |
| Filebrowser, small Python/Node bots | Camera, modem/SIM, Bluetooth, GPS — vendor Android HAL required |
| 540×960 touch UI, full terminal | GPU acceleration, Wayland/Xorg — no DRM, no VT/fbcon |
| Battery charge limiting | Video transcoding, large databases |

## Security

- The web UI is LAN-only by default. Change the initial password immediately.
- Prefer SSH keys; password login can stay disabled.
- Do not expose SSH, Filebrowser or MQTT directly to the internet. Use WireGuard or a similar VPN.
- The repository contains no WiFi password, root password hash, SSH private key, EFS/IMEI data, `properties.bin` or vendor firmware.

## Not included

These must come from your own device or firmware package:

- Stock kernel, DTB, boot/recovery images
- Samsung/MediaTek firmware, `6620_launcher`, `macloader`, `wmt_loader`
- `/system` contents, `properties.bin`
- EFS/NV/IMEI data
- Partition backups

## Screenshots

Text-first repository; screenshots are optional links rather than a gallery:

- [Dashboard](docs/screenshots/dashboard-en.png)
- [Terminal](docs/screenshots/terminal-en.png)

## License

Original code: MIT. Third-party components keep their licenses:

- Qt5 — LGPLv3/GPLv2
- QTermWidget — LGPL-2.0-or-later
- Filebrowser — Apache-2.0
- DejaVu fonts — Bitstream Vera / DejaVu license

See [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md).
