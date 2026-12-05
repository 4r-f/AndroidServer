# Recovery and rollback

## Safety model

Three independent safety nets:

1. **SD fallback rootfs** — `alpine.ext4` on the SD card; the initramfs falls back to it if eMMC mount fails.
2. **Recovery partition** (`p13`) — custom recovery with the SD-based initramfs (SD rootfs + SSH).
3. **Stock boot backup** — restore Android boot if needed.

Keep at least one of them intact at all times.

## Enter recovery

1. Power off (hold Power 10–15 s).
2. Hold **Volume Up + Home + Power**.
3. Release when the Samsung logo appears.
4. Wait 30–60 s. The screen may show `RECOVERY IS NOT SEANDROID ENFORCING`; this is expected.
5. SSH should come up on the configured static IP using the SD rootfs.

## Restore stock boot (back to Android)

From Android/recovery/root:

```sh
dd if=/sdcard/boot.img of=/dev/block/mmcblk0p14 bs=1048576 conv=fsync
sync
reboot
```

If you no longer have the stock image, extract it from your own firmware package. It is not in this repo.

## Restore a working Linux boot

If the eMMC rootfs is broken but the SD fallback works:

```sh
# boot recovery, then write the known-good boot image
dd if=/sdcard/boot_custom.img of=/dev/block/mmcblk0p14 bs=1048576 conv=fsync
sync
```

## eMMC rootfs recovery

Mount `p29` from recovery and inspect:

```sh
mkdir -p /mnt/p29
mount -t ext4 -o ro /dev/block/mmcblk0p29 /mnt/p29
cat /mnt/p29/var/log/boot.log
```

If the filesystem is corrupted, reformat with kernel-3.18-compatible features:

```sh
mke2fs -F -t ext4 -L alpine -m 0 \
  -O ^project,^metadata_csum_seed,^orphan_file /dev/block/mmcblk0p29
```

Then restore from a backup or rebuild the rootfs.

## Important warnings

- Never write to the wrong partition. Verify with `/proc/partitions` and the `by-name` symlinks on your device.
- Do not touch EFS (`p10`), nvram or modem partitions unless you know exactly what you are doing.
- Keep the device charged; a sudden power loss during ext4 writes can corrupt the rootfs.
- The battery guard is not a substitute for backups.
