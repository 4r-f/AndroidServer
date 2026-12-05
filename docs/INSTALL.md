# Installation

> This guide is for **SM-G532F / grandpplte** only. Partition numbers and the boot image format are device-specific. Back up everything first.

## 1. Prerequisites

Host:

- Linux or macOS with Python 3, `e2fsprogs`, `rsync`
- `adb` and/or a working recovery for file transfer
- An Alpine **armhf** minirootfs (Alpine 3.20 recommended)
- Your own stock `boot.img` (for repacking) and backups of boot/recovery/EFS/nvram
- Your own device's vendor files (see “Not included” in README)

Device:

- Bootloader unlocked, custom recovery or root available
- eMMC `userdata` (`p29`) can be erased; this guide formats it

## 2. Back up

From a rooted Android or recovery shell, back up at least:

```sh
dd if=/dev/block/mmcblk0p10 of=/sdcard/efs.img bs=1048576
dd if=/dev/block/mmcblk0p13 of=/sdcard/recovery.img bs=1048576
dd if=/dev/block/mmcblk0p14 of=/sdcard/boot.img bs=1048576
```

Keep copies off the device. Never publish EFS/NV data; it contains IMEI/calibration data.

## 3. Build the rootfs

Extract the Alpine minirootfs into `rootfs/` (the directory is not committed to git), then:

```sh
export SSH_PUBKEY="$(cat ~/.ssh/id_ed25519.pub)"
export WIFI_SSID="YOUR_WIFI_SSID"
export WIFI_PSK="YOUR_WIFI_PASSWORD"
export SERVER_IP=192.168.1.100
export GATEWAY=192.168.1.1
export DNS1=192.168.1.1
export DNS2=1.1.1.1
python3 src/rootfs/build_rootfs.py
```

This creates `rootfs.tar.gz`, writes `/etc/rc.minimal`, `/etc/network.conf`, WiFi config, and (if `SSH_PUBKEY` is set) `root/.ssh/authorized_keys`. Root password is locked (`!`) by default; use SSH keys.

Install a static BusyBox inside the rootfs for the initramfs builder:

```sh
# inside the Alpine rootfs/chroot
apk add busybox-static
ls -l /bin/busybox.static
```

The builder expects `rootfs/bin/busybox.static`.

## 4. Build the initramfs

```sh
python3 src/initramfs/build_initramfs.py
```

Output: `initramfs.cpio.gz`. It first tries `/dev/mmcblk0p29` (eMMC rootfs); if that fails, it falls back to `alpine.ext4` on the SD card.

## 5. Repack the boot image

Use your **stock** boot image:

```sh
python3 src/boot/repack_boot.py stock_boot.img initramfs.cpio.gz boot_custom.img
python3 src/boot/verify_repack.py stock_boot.img boot_custom.img
```

`verify_repack.py` must report that kernel/DTB/addresses/cmdline are unchanged. Do not proceed otherwise.

## 6. Prepare the eMMC rootfs (p29)

The kernel 3.18 ext4 driver rejects newer features, so format with compatible options:

```sh
mke2fs -F -t ext4 -L alpine -m 0 \
  -O ^project,^metadata_csum_seed,^orphan_file /dev/mmcblk0p29
mkdir -p /mnt/newroot
mount -t ext4 -o rw,noatime /dev/mmcblk0p29 /mnt/newroot
tar -xzf rootfs.tar.gz -C /mnt/newroot
mkdir -p /mnt/newroot/{proc,sys,dev,run,tmp,mnt}
sync
umount /mnt/newroot
```

If you are migrating a running SD rootfs, use `rsync -aHA --numeric-ids` and exclude `/proc /sys /dev /run /tmp /mnt /system /efs`.

## 7. Flash boot

From recovery/root:

```sh
dd if=boot_custom.img of=/dev/block/mmcblk0p14 bs=1048576 conv=fsync
sync
md5sum /dev/block/mmcblk0p14
```

Keep `stock_boot.img` and the SD fallback rootfs intact.

## 8. First boot

- Insert the SD card with `alpine.ext4` (fallback) if you have one.
- Power on normally. The screen may stay on the Samsung logo for a while; there is no fbcon.
- Wait for WiFi and SSH. Default static IP comes from `/etc/network.conf`.

```sh
ssh -i ~/.ssh/id_ed25519 root@192.168.1.100
```

## 9. Install the dashboard and services

On the device:

```sh
apk add qt5-qtbase qt5-qtbase-x11 qtermwidget fontconfig font-dejavu \
        gcc g++ musl-dev make pkgconf qt5-qtbase-dev

make -C src/panel install
install -Dm755 src/scripts/battery-guard /usr/local/bin/battery-guard
install -Dm755 src/scripts/net-reconnect /usr/local/bin/net-reconnect
install -Dm755 src/scripts/filebrowser-run /usr/local/bin/filebrowser-run
install -Dm644 src/scripts/battery-guard.conf.example /etc/battery-guard.conf
install -Dm644 config/panel.conf.example /etc/panel.conf
install -Dm644 config/network.conf.example /etc/network.conf
```

Adjust `/etc/panel.conf` (`PANEL_LANG=en` or `tr`), `/etc/network.conf`, `/etc/wpa_supplicant/wpa_supplicant.conf`.

## 10. Web UI (optional)

See [WEBUI.md](WEBUI.md).

## 11. Verify

```sh
mount | grep ' / '
df -h /
pidof panel
pidof filebrowser
pidof battery-guard
free -m
```

Expected: root on `/dev/mmcblk0p29`, dashboard visible, web UI reachable, battery guard running, idle RAM around 50–60 MB.

## Troubleshooting

- **Black screen / Samsung logo loop**: boot image or initramfs problem. Enter recovery (Vol Up + Home + Power) and restore `stock_boot.img` or the SD-based boot image.
- **No SSH**: check `/var/log/boot.log`, WiFi association, `/etc/network.conf`, and `wpa_supplicant`.
- **No panel**: check `/var/log/panel.log`; `QT_QPA_PLATFORM=linuxfb:fb=/dev/fb0`.
- **No web UI**: check `/var/log/filebrowser.log`; port 8080; `pidof filebrowser`.
- **Ext4 mount fails**: reformat with the feature flags above; kernel 3.18 does not support `project`, `metadata_csum_seed`, `orphan_file`.
