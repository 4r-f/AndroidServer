# Third-party components and licenses

This repository contains original integration code plus links to / dependencies on third-party software.

| Component | License | Notes |
|---|---|---|
| **Qt5** (`qt5-qtbase`, `qt5-qtbase-x11`) | LGPLv3 / GPLv2 (Qt Company) | Dynamically linked |
| **QTermWidget** | LGPL-2.0-or-later (LXQt) | Terminal widget library |
| **Filebrowser** | Apache-2.0 | Web file manager (Go binary) |
| **DejaVu fonts** | Bitstream Vera / DejaVu license | UI font |
| **Alpine Linux packages** | Various free licenses | `apk` packages: bash, dropbear, wpa_supplicant, etc. |
| **BusyBox** | GPLv2 | Initramfs and rootfs userland |

## LGPL compliance (Qt / QTermWidget)

When redistributing a device image that contains Qt/QTermWidget:

- keep the license notices,
- allow replacement of the dynamically linked libraries,
- provide access to the corresponding source (or a written offer where required).

This repository provides the panel source (`src/panel/panel.cpp`) and build instructions.

## Not included

The following are **not** part of this repository and must be obtained from your own device or your own firmware package:

- Samsung/MediaTek kernel, DTB, boot/recovery images
- `6620_launcher`, `macloader`, `wmt_loader`
- `/system` partition contents and firmware
- `properties.bin`
- EFS/NV/IMEI data
- Partition backups

Do not redistribute vendor blobs without permission.

## Project license

Original code in this repository is MIT-licensed; see `LICENSE`.
