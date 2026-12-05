#!/usr/bin/env python3
"""Compare stock and repacked images: are kernel/DTB/fields identical?"""
import sys, struct, hashlib

def parse(d):
    assert d[:8] == b"ANDROID!"
    f = struct.unpack_from("<9I", d, 8)
    return dict(ks=f[0], ka=f[1], rs=f[2], ra=f[3], ss=f[4], sa=f[5], ta=f[6], ps=f[7], dt=f[8])

def parts(d):
    h = parse(d); ps = h["ps"]
    def pg(n): return (n + ps - 1)//ps*ps
    o = ps
    k = d[o:o+h["ks"]]; o += pg(h["ks"])
    r = d[o:o+h["rs"]]; o += pg(h["rs"])
    s = d[o:o+h["ss"]]; o += pg(h["ss"])
    dt = d[o:o+h["dt"]]; o += pg(h["dt"]) if h["dt"] else 0
    return h, k, r, s, dt, o

def main(a, b):
    da, db = open(a,"rb").read(), open(b,"rb").read()
    ha, ka, ra, sa, dta, enda = parts(da)
    hb, kb, rb, sb, dtb, endb = parts(db)
    print(f"{a}: size={len(da)}")
    print(f"{b}: size={len(db)}")
    print("kernel same :", ka == kb, f"({len(ka)} B)")
    print("dtb same    :", dta == dtb, f"({len(dta)} B)")
    print("second same :", sa == sb)
    print("page_size   :", ha['ps'] == hb['ps'], ha['ps'])
    print("addresses   :", all(ha[k]==hb[k] for k in ('ka','ra','sa','ta')), {k:hex(ha[k]) for k in ('ka','ra','sa','ta')})
    print("cmdline same:", da[64:64+512] == db[64:64+512])
    print("ramdisk     : eski", len(ra), "yeni", len(rb), "farkli", ra != rb)
    # is the padded tail after kernel/ramdisk/dtb all zero?
    tail = db[endb:]
    print("kuyruk sifir:", tail == b"\x00"*len(tail), f"({len(tail)} B)")
    ok = (ka==kb and dta==dtb and ha['ps']==hb['ps'] and all(ha[k]==hb[k] for k in ('ka','ra','sa','ta')))
    print("RESULT:", "SAFE (kernel/dtb preserved)" if ok else "ERROR")
    return 0 if ok else 1

if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2]))
