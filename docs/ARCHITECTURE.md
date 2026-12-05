# Architecture

## Boot chain

```
Boot ROM → LK bootloader
  └─ boot partition (mmcblk0p14)
       ├─ vendor kernel 3.18.19 (armv7l)
       ├─ device tree (DTB)
       └─ custom initramfs (BusyBox, static)
            ├─ 1. try /dev/mmcblk0p29 (ext4) → /newroot
            ├─ 2. fallback: SD card alpine.ext4 (loop) → /newroot
            └─ switch_root → /sbin/init → /etc/rc.minimal
```

The stock kernel and DTB are **not modified**. `src/boot/repack_boot.py` replaces only the ramdisk and preserves kernel, DTB, load addresses, page size, cmdline and image size.

## Partitions (SM-G532F)

| Partition | Device | Size | Role |
|---|---|---|---|
| EFS | `mmcblk0p10` | 8 MB | modem/NV data; mounted read-write as `/efs` |
| recovery | `mmcblk0p13` | 16 MB | custom recovery (SD-rootfs fallback) |
| boot | `mmcblk0p14` | 16 MB | vendor kernel + custom initramfs |
| system | `mmcblk0p26` | 2.9 GB | Android system; read-only `/system`, needed for WiFi firmware/binaries |
| cache | `mmcblk0p27` | 400 MB | boot log / scratch |
| userdata | `mmcblk0p29` | 3.8 GB | **Linux rootfs** (primary) |
| SD | `mmcblk1p1` | 32 GB (example) | data/backup, optionally `alpine.ext4` fallback |

`/system` is kept because the MediaTek WiFi chain needs:

- `/system/bin/wmt_loader`
- `/system/bin/6620_launcher`
- `/system/lib/*`
- `/system/etc/firmware/*`

The initramfs also copies firmware to `/lib/firmware` and `/etc/firmware`.

## Rootfs

- armhf Alpine Linux 3.20
- BusyBox init + `/etc/rc.minimal` (no OpenRC/systemd)
- `devtmpfs` is not available in this kernel, so `/dev` is a tmpfs and required nodes are created with `mknod`; `mdev -s` fills the rest.
- There is no VT/fbcon; the UI draws directly to `/dev/fb0` through Qt's `linuxfb` platform plugin.
- There is no DRM/GBM; Wayland and Xorg are not usable.

## Start sequence (`/etc/rc.minimal`)

1. Mount `/proc`, `/sys`; create `/dev` tmpfs and basic nodes.
2. Mount devpts, run `mdev -s`; ensure `mmcblk0p26` / `mmcblk0p10` nodes.
3. Mount SD as `/mnt/sd` (data disk).
4. Copy `properties.bin` to `/dev/__properties__` (required by the MediaTek WiFi daemon).
5. Start a 240 s network watchdog.
6. Mount `/system` (ro) and `/efs`; copy firmware.
7. Run `wmt_loader` and `6620_launcher`, enable `wmtWifi`, optionally run `macloader`.
8. Start `wpa_supplicant`, apply static IP (`/etc/network.conf`).
9. Start supervised services:
   - `dropbear` (SSH)
   - `/usr/local/bin/panel-run` (dashboard)
   - `/usr/local/bin/filebrowser-run` (web UI)
   - `/usr/local/bin/battery-guard` (charge protection)
10. Wait for network + SSH, then mark boot OK.

## Dashboard

- `src/panel/panel.cpp`: Qt5 Widgets, `linuxfb`, evdev multitouch.
- 540×960 fixed layout, bottom navigation, dark theme.
- Pages: Status, Services, Network, Storage, Power, Terminal.
- Terminal uses `QTermWidget` (real PTY + VT100).
- Language: English default; Turkish when `PANEL_LANG=tr` (env or `/etc/panel.conf`).
- Runs under a supervisor in `rc.minimal`; a crash restarts it.

## Web UI

- Filebrowser (Go static binary, armv7) supervised by `rc.minimal`.
- Root scope `/`, port 8080, JSON auth.
- Managed from the Services page (start/stop/restart).

## Battery guard

- Reads `/sys/class/power_supply/battery/{capacity,temp,batt_slate_mode}`.
- Writes `batt_slate_mode` to stop/resume charging (Samsung vendor node).
- Thresholds in `/etc/battery-guard.conf`; logs in `/var/log/battery-guard.log`.

## Safety nets

- SD fallback rootfs (`alpine.ext4`) is still present and is used if eMMC mount fails.
- Recovery partition contains the SD-based initramfs.
- Stock boot image backup allows returning to Android.
