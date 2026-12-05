#!/usr/bin/env python3
"""Replace only the ramdisk in an Android boot/recovery image.
Kernel, DTB, load addresses, page size, cmdline and total size are preserved.
Usage: python3 repack_boot.py <input.img> <initramfs.cpio.gz> <output.img>"""
import sys, struct, hashlib

def parse(data):
    assert data[:8] == b"ANDROID!", "missing ANDROID! magic"
    (ks, ka, rs, ra, ss, sa, ta, ps, hdr) = struct.unpack_from("<9I", data, 8)
    return dict(ks=ks, ka=ka, rs=rs, ra=ra, ss=ss, sa=sa, ta=ta, ps=ps, dt=hdr)

def main(inp, ramdisk_path, out):
    data = open(inp, "rb").read()
    h = parse(data)
    ps = h["ps"]
    def pages(n): return (n + ps - 1) // ps * ps

    off = ps
    kernel = data[off:off+h["ks"]]; off += pages(h["ks"])
    old_ram = data[off:off+h["rs"]]; off += pages(h["rs"])
    second = data[off:off+h["ss"]]; off += pages(h["ss"])
    dt = data[off:off+h["dt"]]; off += pages(h["dt"]) if h["dt"] else 0

    new_ram = open(ramdisk_path, "rb").read()
    print(f"input: {inp} ({len(data)} B)")
    print(f"  kernel={h['ks']}  eski_ramdisk={h['rs']}  yeni_ramdisk={len(new_ram)}  dt={h['dt']}  page={ps}")
    print(f"  eski ramdisk md5={hashlib.md5(old_ram).hexdigest()}")

    # copy header page, update ramdisk_size
    header = bytearray(data[:ps])
    struct.pack_into("<I", header, 16, len(new_ram))
    # id = sha1(kernel+ramdisk+second+dt), 576..608
    sha = hashlib.sha1(kernel + new_ram + second + dt).digest()
    header[576:596] = sha
    header[596:608] = b"\x00" * 12

    body = bytearray()
    body += header
    body += kernel + b"\x00" * (pages(len(kernel)) - len(kernel))
    body += new_ram + b"\x00" * (pages(len(new_ram)) - len(new_ram))
    if second:
        body += second + b"\x00" * (pages(len(second)) - len(second))
    if dt:
        body += dt + b"\x00" * (pages(len(dt)) - len(dt))
    # keep total size (must fit partition)
    if len(body) < len(data):
        body += b"\x00" * (len(data) - len(body))
    elif len(body) > len(data):
        print(f"  !! WARNING: new image is larger ({len(body)} > {len(data)})")

    open(out, "wb").write(body)
    # dogrulama: yeniden parse
    d2 = open(out, "rb").read()
    h2 = parse(d2)
    off2 = h2["ps"] + pages(h2["ks"])
    r2 = d2[off2:off2+h2["rs"]]
    print(f"output: {out} ({len(d2)} B)  new ramdisk md5={hashlib.md5(r2).hexdigest()}  match={r2 == new_ram}")
    assert r2 == new_ram, "repack dogrulama basarisiz"

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
