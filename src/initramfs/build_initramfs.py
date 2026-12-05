#!/usr/bin/env python3
"""Build a minimal initramfs (cpio newc + gzip).
This kernel has no devtmpfs -> /dev tmpfs + manual mknod. Logs to /dev/kmsg."""
import os, gzip, shutil

STAGE = "initramfs_stage"
OUT = "initramfs.cpio.gz"
BUSYBOX = "rootfs/bin/busybox.static"

INIT = r'''#!/bin/busybox sh
BB=/bin/busybox
export PATH=/bin:/sbin
$BB mount -t proc proc /proc 2>/dev/null
$BB mount -t sysfs sys /sys 2>/dev/null
$BB mount -t tmpfs -o mode=755,size=8M none /dev 2>/dev/null
$BB mkdir -p /dev/block /dev/pts /mnt/cache /mnt/sd /newroot
$BB mknod -m 600 /dev/console c 5 1 2>/dev/null
$BB mknod -m 666 /dev/null c 1 3 2>/dev/null
$BB mknod -m 666 /dev/zero c 1 5 2>/dev/null
$BB mknod -m 666 /dev/full c 1 7 2>/dev/null
$BB mknod -m 666 /dev/random c 1 8 2>/dev/null
$BB mknod -m 666 /dev/urandom c 1 9 2>/dev/null
$BB mknod -m 620 /dev/kmsg c 1 11 2>/dev/null
$BB mknod -m 666 /dev/tty c 5 0 2>/dev/null
$BB mknod -m 666 /dev/ptmx c 5 2 2>/dev/null

$BB mknod -m 660 /dev/block/mmcblk0 b 179 0 2>/dev/null
$BB mknod -m 660 /dev/block/mmcblk0p13 b 179 13 2>/dev/null
$BB mknod -m 660 /dev/block/mmcblk0p14 b 179 14 2>/dev/null
$BB mknod -m 660 /dev/block/mmcblk0p26 b 179 26 2>/dev/null
$BB mknod -m 660 /dev/block/mmcblk0p27 b 179 27 2>/dev/null
$BB mknod -m 660 /dev/block/mmcblk0p29 b 179 29 2>/dev/null
$BB mknod -m 660 /dev/block/mmcblk1 b 179 128 2>/dev/null
$BB mknod -m 660 /dev/block/mmcblk1p1 b 179 129 2>/dev/null
for i in 0 1 2 3 4 5 6 7; do $BB mknod -m 660 /dev/block/loop$i b 7 $i 2>/dev/null; done

k(){ echo "[init] $*" > /dev/kmsg 2>/dev/null; }
k "==== init v3 start (no devtmpfs, tmpfs+mknod) ===="

LOGF=
$BB mount -t ext4 -o rw /dev/block/mmcblk0p27 /mnt/cache 2>/dev/null && LOGF=/mnt/cache/mt6737-boot.log
k "cache log: ${LOGF:-FAIL}"
l(){ k "$*"; [ -n "$LOGF" ] && echo "[init] $*" >> "$LOGF"; }

l "partlar: $($BB cat /proc/partitions | $BB grep -E 'mmcblk0p29|mmcblk1' | $BB tr '\n' ' ')"

# --- 1) eMMC userdata (p29) primary rootfs ---
i=0
while [ $i -lt 40 ]; do
  SZ=$($BB cat /sys/class/block/mmcblk0p29/size 2>/dev/null)
  [ -n "$SZ" ] && [ "$SZ" != "0" ] && break
  $BB sleep 0.5
  i=$((i+1))
done
l "p29 wait tick: $i size=${SZ:-?}"

MOUNTED=0
if $BB mount -t ext4 -o rw,noatime /dev/block/mmcblk0p29 /newroot 2>/dev/null; then
  if [ -x /newroot/sbin/init ]; then
    MOUNTED=1; l "eMMC rootfs mount OK"
  else
    l "eMMC mount OK but /sbin/init missing"
    $BB umount /newroot
  fi
else
  l "eMMC mount FAIL"
fi

# --- 2) fallback: alpine.ext4 on SD ---
if [ "$MOUNTED" != "1" ]; then
  i=0
  while [ $i -lt 40 ]; do
    SZ=$($BB cat /sys/class/block/mmcblk1p1/size 2>/dev/null)
    [ -n "$SZ" ] && [ "$SZ" != "0" ] && break
    $BB sleep 0.5
    i=$((i+1))
  done
  l "SD wait tick: $i"

  SD=
  for p in /dev/block/mmcblk1p1 /dev/block/mmcblk1; do
    [ -b "$p" ] || { l "$p node missing"; continue; }
    if $BB mount -t vfat -o rw "$p" /mnt/sd 2>/dev/null; then SD=$p; l "$p mount OK"; break; fi
    if $BB mount -t vfat -o ro "$p" /mnt/sd 2>/dev/null; then SD=$p; l "$p ro mount OK"; break; fi
    if $BB mount -t exfat "$p" /mnt/sd 2>/dev/null; then SD=$p; l "$p exfat mount OK"; break; fi
    ERR=$($BB mount -t vfat "$p" /mnt/sd 2>&1); l "$p mount FAIL: $ERR"
  done
  l "SD: ${SD:-FAIL}"

  IMG=/mnt/sd/alpine.ext4
  if [ -n "$SD" ] && [ -f "$IMG" ]; then
    LOOP=/dev/block/loop0
    $BB losetup "$LOOP" "$IMG"; l "losetup rc=$?"
    if $BB mount -t ext4 "$LOOP" /newroot 2>/dev/null; then
      MOUNTED=1; l "SD rootfs mount OK"
    else
      l "SD rootfs mount FAIL"
    fi
  else
    l "SD missing or image missing: $IMG"
  fi
fi

if [ "$MOUNTED" = "1" ] && [ -x /newroot/sbin/init ]; then
  l "switch_root"
  $BB mount -t proc proc /newroot/proc 2>/dev/null
  exec $BB switch_root /newroot /sbin/init
fi

l "FALLBACK: rebooting in 30s"
$BB sleep 30
$BB reboot -f
'''

def build_stage():
    shutil.rmtree(STAGE, ignore_errors=True)
    os.makedirs(STAGE + "/bin"); os.makedirs(STAGE + "/dev")
    os.makedirs(STAGE + "/proc"); os.makedirs(STAGE + "/sys")
    os.makedirs(STAGE + "/mnt"); os.makedirs(STAGE + "/newroot")
    shutil.copy2(BUSYBOX, STAGE + "/bin/busybox")
    os.chmod(STAGE + "/bin/busybox", 0o755)
    with open(STAGE + "/init", "w") as f:
        f.write(INIT)
    os.chmod(STAGE + "/init", 0o755)

def cpio_entry(name, mode, data=b"", ino=0):
    fields = [ino, mode, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(name)+1, 0]
    out = b"070701" + b"".join(b"%08X" % x for x in fields) + name.encode() + b"\x00"
    out += b"\x00" * ((4 - len(out) % 4) % 4)
    out += data + b"\x00" * ((4 - len(data) % 4) % 4)
    return out

def build_cpio():
    entries = [
        (".", 0o040755, b""), ("bin", 0o040755, b""),
        ("bin/busybox", 0o100755, open(STAGE + "/bin/busybox", "rb").read()),
        ("init", 0o100755, open(STAGE + "/init", "rb").read()),
        ("dev", 0o040755, b""), ("proc", 0o040755, b""), ("sys", 0o040755, b""),
        ("mnt", 0o040755, b""), ("newroot", 0o040755, b""),
    ]
    buf = b""
    for i, (n, m, d) in enumerate(entries, 1):
        buf += cpio_entry(n, m, d, ino=i)
    buf += cpio_entry("TRAILER!!!", 0, b"", ino=0)
    open(OUT, "wb").write(gzip.compress(buf, mtime=0))
    print("written:", OUT, os.path.getsize(OUT), "bytes")

if __name__ == "__main__":
    build_stage(); build_cpio()
