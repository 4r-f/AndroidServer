#!/usr/bin/env python3
"""Build and configure an armhf Alpine rootfs and create rootfs.tar.gz.
This script only writes local files; it never touches the device.

Environment variables:
  SSH_PUBKEY          public key to install for root
  ROOT_PASSWORD_HASH  crypt(3) hash; "!" locks password login
  WIFI_SSID/PSK       WiFi credentials
  SERVER_IP/GATEWAY   static network settings
  DNS1/DNS2           resolvers
  WIFI_MAC            optional MAC address
"""
import os, tarfile, shutil

ROOT = "rootfs"
PUBKEY = os.environ.get("SSH_PUBKEY", "")
ROOT_HASH = os.environ.get("ROOT_PASSWORD_HASH", "!")
WIFI_SSID = os.environ.get("WIFI_SSID", "YOUR_WIFI_SSID")
WIFI_PSK = os.environ.get("WIFI_PSK", "YOUR_WIFI_PASSWORD")
SERVER_IP = os.environ.get("SERVER_IP", "192.168.1.100")
GATEWAY = os.environ.get("GATEWAY", "192.168.1.1")
DNS1 = os.environ.get("DNS1", "192.168.1.1")
DNS2 = os.environ.get("DNS2", "1.1.1.1")
WIFI_MAC = os.environ.get("WIFI_MAC", "")

HERE = os.path.dirname(os.path.abspath(__file__))
RC = open(os.path.join(HERE, "rc.minimal")).read()

FILES = {
"etc/hostname": "mt6737\n",
"etc/hosts": "127.0.0.1 localhost mt6737\n::1 localhost\n",
"etc/resolv.conf": "nameserver 1.1.1.1\nnameserver 8.8.8.8\n",
"etc/network.conf": f"SERVER_IP={SERVER_IP}\nGATEWAY={GATEWAY}\nDNS1={DNS1}\nDNS2={DNS2}\nWIFI_MAC={WIFI_MAC}\n",
"etc/fstab": "proc /proc proc defaults 0 0\nsysfs /sys sysfs defaults 0 0\ndevtmpfs /dev devtmpfs defaults 0 0\ntmpfs /run tmpfs defaults 0 0\n",
"etc/inittab": "::sysinit:/etc/rc.minimal\ntty1::respawn:/sbin/getty -L tty1 115200 vt100\n::ctrlaltdel:/sbin/reboot\n::shutdown:/bin/umount -a -r 2>/dev/null\n",
"etc/motd": "MT6737 (grandpplte) minimal server\n",
"etc/rc.minimal": RC,
"etc/udhcpc.script": r'''#!/bin/sh
[ -z "$1" ] && exit 1
case "$1" in
  deconfig) ip addr flush dev "$interface" ;;
  bound|renew)
    ip addr add "$ip/$mask" dev "$interface"
    [ -n "$router" ] && ip route add default via "$router" dev "$interface"
    : > /etc/resolv.conf
    [ -n "$dns" ] && for d in $dns; do echo "nameserver $d" >> /etc/resolv.conf; done
    ;;
esac
''',
"etc/wpa_supplicant/wpa_supplicant.conf": (
    "ctrl_interface=/var/run/wpa_supplicant\n"
    "update_config=1\n"
    "network={\n"
    f'    ssid="{WIFI_SSID}"\n'
    f'    psk="{WIFI_PSK}"\n'
    "}\n"),
}

MODES = {
"etc/shadow": 0o600, "etc/dropbear": 0o700, "root": 0o700,
"root/.ssh": 0o700, "root/.ssh/authorized_keys": 0o600,
"etc/rc.minimal": 0o755, "etc/udhcpc.script": 0o755,
}

if PUBKEY:
    FILES["root/.ssh/authorized_keys"] = PUBKEY + "\n"

def write_files():
    for rel, content in FILES.items():
        p = os.path.join(ROOT, rel); os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "w").write(content)
    sh = os.path.join(ROOT, "etc/shadow")
    lines = []
    for line in open(sh).read().splitlines():
        if line.startswith("root:"):
            line = "root:" + ROOT_HASH + ":0::::::"
        lines.append(line)
    open(sh, "w").write("\n".join(lines) + "\n")
    for rel, m in MODES.items():
        path = os.path.join(ROOT, rel)
        if os.path.exists(path):
            os.chmod(path, m)

def make_tar(out="rootfs.tar.gz"):
    def filt(ti):
        ti.uid = 0; ti.gid = 0; ti.uname = "root"; ti.gname = "root"
        return ti if (ti.isdir() or ti.isreg() or ti.issym() or ti.islnk()) else None
    with tarfile.open(out, "w:gz") as tf:
        tf.add(ROOT, arcname=".", recursive=True, filter=filt)
    print("written:", out, os.path.getsize(out), "bytes")

if __name__ == "__main__":
    write_files()
    if os.path.exists("properties.bin"):
        shutil.copyfile("properties.bin", os.path.join(ROOT, "etc/properties.bin"))
    make_tar(); print("rootfs ready")
