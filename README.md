# AndroidServer

Turn a **Samsung Galaxy Grand Prime+ (SM-G532F)** into a small, Android-free Linux server with:

- a touch dashboard (Qt5 / linuxfb),
- a full PTY terminal (QTermWidget),
- a web file manager (Filebrowser),
- battery charge protection,
- SSH, WiFi and service management.

The stock kernel and DTB are kept. Only the boot ramdisk is replaced. The root filesystem lives on the internal eMMC (`userdata`, `p29`); the SD card is used as a data/backup disk.

> Android is not running in the background. No framework, no Zygote, no system_server. Idle userland is around **50–60 MB RAM**, including the dashboard, web UI and battery guard.

## Screenshots

| Dashboard | Services |
|---|---|
| ![Dashboard](docs/screenshots/dashboard-en.png) | ![Services](docs/screenshots/services-en.png) |

| Storage | Power |
|---|---|
| ![Storage](docs/screenshots/storage-en.png) | ![Power](docs/screenshots/power-en.png) |

| Terminal | Turkish UI |
|---|---|
| ![Terminal](docs/screenshots/terminal-en.png) | ![Turkish](docs/screenshots/dashboard-tr.png) |

## Features

| Feature | Details |
|---|---|
| **Boot** | Vendor kernel 3.18 + custom initramfs; rootfs on eMMC `p29` |
| **Rootfs** | armhf Alpine Linux 3.20 |
| **SSH** | Dropbear, supervised, key-based login |
| **WiFi** | MediaTek `6620_launcher` + `wpa_supplicant`, static IP |
| **Dashboard** | CPU, RAM, temperature, battery, uptime, network, storage |
| **Terminal** | Real PTY + bash, live output, no timeout, on-screen keyboard, Ctrl+C, scrollback |
| **Services** | Start/stop/restart SSH, WiFi, panel, Filebrowser, cron; optional lighttpd/mosquitto |
| **Battery** | Stops charging at 80 %, resumes at 75 %, temperature cut-off |
| **Web UI** | Filebrowser on port 8080, full disk access, upload/download |
| **i18n** | English by default; Turkish via `PANEL_LANG=tr` |
| **Recovery** | SD fallback rootfs + custom recovery partition + stock boot backup |

## Hardware

- Samsung SM-G532F / `grandpplte`, MediaTek MT6737, 4× Cortex-A53, 1.4 GB RAM
- 8 GB eMMC, microSD
- 540×960 display, capacitive touch (evdev multitouch)
- WiFi 2.4 GHz, Bluetooth/GPS/modem/camera present but not usable from plain Linux
- No hardware AES; WireGuard (ChaCha20) performs well

See [docs/HARDWARE.md](docs/HARDWARE.md) for the full hardware inventory and limitations.

## Architecture

```
Boot ROM / LK
  └─ boot partition (p14): vendor kernel + custom initramfs
       ├─ mount /dev/mmcblk0p29 (ext4) as /        [primary]
       └─ fallback: mount SD alpine.ext4 (loop)     [safety net]
            └─ switch_root → /sbin/init → /etc/rc.minimal
                 ├─ /system (p26, read-only): WiFi firmware/binaries
                 ├─ /efs (p10): modem/NV data
                 ├─ wpa_supplicant + static IP
                 ├─ dropbear supervisor
                 ├─ panel supervisor (Qt dashboard)
                 ├─ filebrowser supervisor (web UI)
                 └─ battery-guard supervisor
```

More detail: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Quick start

> **Read [docs/INSTALL.md](docs/INSTALL.md) and [docs/RECOVERY.md](docs/RECOVERY.md) first.** Flashing a boot image can brick a device if the model/partition layout differs.

1. **Back up** boot, recovery, EFS, nvram and other critical partitions from your own device.
2. Extract the Alpine armhf rootfs into `rootfs/`.
3. Configure the build:

   ```sh
   export SSH_PUBKEY="$(cat ~/.ssh/id_ed25519.pub)"
   export WIFI_SSID="YOUR_WIFI_SSID"
   export WIFI_PSK="YOUR_WIFI_PASSWORD"
   export SERVER_IP=192.168.1.100
   export GATEWAY=192.168.1.1
   python3 src/rootfs/build_rootfs.py
   ```

4. Build the initramfs:

   ```sh
   python3 src/initramfs/build_initramfs.py
   ```

5. Repack your **stock** boot image with the new ramdisk, then verify it:

   ```sh
   python3 src/boot/repack_boot.py stock_boot.img initramfs.cpio.gz boot_custom.img
   python3 src/boot/verify_repack.py stock_boot.img boot_custom.img
   ```

6. Flash `boot_custom.img` to the boot partition (`p14` on SM-G532F) and keep a stock boot backup.
7. On the device, install the panel and scripts:

   ```sh
   make -C src/panel install
   install -Dm755 src/scripts/battery-guard /usr/local/bin/battery-guard
   install -Dm755 src/scripts/net-reconnect /usr/local/bin/net-reconnect
   install -Dm755 src/scripts/filebrowser-run /usr/local/bin/filebrowser-run
   install -Dm644 src/scripts/battery-guard.conf.example /etc/battery-guard.conf
   install -Dm644 config/panel.conf.example /etc/panel.conf
   install -Dm644 config/network.conf.example /etc/network.conf
   ```

8. Configure WiFi in `/etc/wpa_supplicant/wpa_supplicant.conf`, then reboot.

## Configuration

| File | Purpose |
|---|---|
| `/etc/panel.conf` | `PANEL_LANG=en` or `tr` |
| `/etc/network.conf` | `SERVER_IP`, `GATEWAY`, `DNS1`, `DNS2`, optional `WIFI_MAC` |
| `/etc/battery-guard.conf` | `STOP`, `RESUME`, `TEMP_STOP`, `TEMP_RESUME` |
| `/etc/wpa_supplicant/wpa_supplicant.conf` | WiFi SSID/PSK |
| `/etc/filebrowser/filebrowser.db` | Filebrowser database and users |

Panel language can also be overridden per run:

```sh
PANEL_LANG=en /usr/local/bin/panel-run --screenshot /tmp/panel.png
PANEL_LANG=tr /usr/local/bin/panel-run
```

## What works / what does not

| Works | Does not / hard |
|---|---|
| SSH, MQTT, DNS, small web server, rsync, cron | Docker/Kubernetes (no pid/net namespaces, no cgroups mount) |
| WireGuard (ChaCha20 ~99 MB/s) | AES-heavy VPN/TLS at high throughput (~28 MB/s, no AES instructions) |
| Filebrowser, small Python/Node bots | Camera, modem/SIM, Bluetooth, GPS (vendor Android HAL required) |
| 540×960 touch UI, full terminal | GPU acceleration, Wayland/Xorg (no DRM, no VT/fbcon) |
| Battery charge limiting | Heavy video transcoding, large databases |

## Security

- The web UI is exposed on the LAN. **Change the default password** after the first login.
- Use SSH keys; password login can remain disabled.
- This is a LAN appliance; do not expose SSH, Filebrowser or MQTT directly to the internet. Use WireGuard.
- The repo contains **no** WiFi password, root password hash, SSH key, EFS/IMEI data or vendor firmware. You must supply your own.

## Not included (proprietary / device-specific)

- Stock kernel, DTB, boot/recovery images
- Samsung/MediaTek firmware, `6620_launcher`, `macloader`, `wmt_loader`
- `/system` partition contents, `properties.bin`, EFS/NV data
- Partition backups

Extract these from **your own device**; do not redistribute them.

## License

Our code is released under the MIT License. Third-party components keep their own licenses:

- Qt5 — LGPLv3/GPLv2
- QTermWidget — LGPL-2.0-or-later
- Filebrowser — Apache-2.0
- DejaVu fonts — Bitstream Vera / DejaVu license

See [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md).

## Turkish

Türkçe özet ve cihazdaki Türkçe arayüz için [README.tr.md](README.tr.md).
