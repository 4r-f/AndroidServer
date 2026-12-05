#!/usr/bin/env python3
"""Standard Android boot image (ANDROID!) unpacker - read only.
Extracts kernel / ramdisk / dtb and prints header fields."""
import sys, struct, os

def cstr(b):
    return b.split(b"\x00", 1)[0].decode(errors="replace")

def unpack(path, outdir):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"ANDROID!":
        print(f"{path}: missing ANDROID! magic (first 8: {data[:8]!r})")
        return
    (kernel_size, kernel_addr, ramdisk_size, ramdisk_addr,
     second_size, second_addr, tags_addr, page_size, hdr) = struct.unpack_from("<9I", data, 8)
    os_version = struct.unpack_from("<I", data, 44)[0]
    name = cstr(data[48:64])
    cmdline = cstr(data[64:576])
    print(f"=== {path} ===")
    print(f"kernel_size = {kernel_size}  addr=0x{kernel_addr:08x}")
    print(f"ramdisk_size= {ramdisk_size}  addr=0x{ramdisk_addr:08x}")
    print(f"second_size = {second_size}  addr=0x{second_addr:08x}")
    print(f"tags_addr   = 0x{tags_addr:08x}")
    print(f"page_size   = {page_size}")
    print(f"field@40    = 0x{hdr:08x}  (dt_size/header_version olabilir)")
    print(f"os_version  = 0x{os_version:08x}")
    print(f"name        = {name!r}")
    print(f"cmdline     = {cmdline!r}")

    def pages(n):
        return (n + page_size - 1) // page_size * page_size

    off = page_size
    kernel = data[off:off+kernel_size]; off += pages(kernel_size)
    ramdisk = data[off:off+ramdisk_size]; off += pages(ramdisk_size)
    second = data[off:off+second_size]; off += pages(second_size)
    dt = data[off:off+hdr]; off += pages(hdr) if hdr else 0

    base = os.path.join(outdir, os.path.basename(path).replace(".img", ""))
    os.makedirs(base, exist_ok=True)
    open(base + "/kernel", "wb").write(kernel)
    open(base + "/ramdisk.cpio.gz", "wb").write(ramdisk)
    if second:
        open(base + "/second", "wb").write(second)
    if dt:
        open(base + "/dt.img", "wb").write(dt)
    # kernel turu
    head = kernel[:4]
    print(f"kernel ilk 4 byte: {head!r} ({'gzip' if head[:2]==b'\\x1f\\x8b' else 'raw/zImage?'})")
    print(f"ramdisk ilk 4   : {ramdisk[:4]!r} ({'gzip' if ramdisk[:2]==b'\\x1f\\x8b' else '?'})")
    print(f"output -> {base}/  (kernel, ramdisk.cpio.gz{', second' if second else ''}{', dt.img' if dt else ''})")

if __name__ == "__main__":
    unpack(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "boot_unpacked")
