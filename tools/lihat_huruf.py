#!/usr/bin/env python3
"""Penampil huruf/tekstur PSP (bahan terjemahan). Tanpa pustaka tambahan.

Masukan: dump.bin (L + R + Minus di Switch: 2 MB VRAM lalu 32 MB RAM),
atau berkas biasa (alamat = posisi di berkas).

  python3 lihat_huruf.py dump.bin --daftar
  python3 lihat_huruf.py dump.bin --alamat 0x0411E240 --lebar 256 --tinggi 256
  python3 lihat_huruf.py dump.bin --alamat 0x09ECB340 --slz --lompat 0x620 \
          --lebar 1024 --swizzle -o dialog.png

Alamat di atas contoh; isinya berbeda di tiap layar.
"""
import argparse, struct, sys, zlib

VRAM, RAM, UKURAN_DUMP = 0x200000, 0x2000000, 0x2200000


def posisi(data, alamat):
    if len(data) != UKURAN_DUMP:
        return alamat
    a = alamat & 0x1FFFFFFF
    if 0x04000000 <= a < 0x04000000 + VRAM:
        return a - 0x04000000
    if 0x08000000 <= a < 0x08000000 + RAM:
        return VRAM + a - 0x08000000
    sys.exit("alamat di luar VRAM/RAM: 0x%08X" % alamat)


def lz(src, p, out, n):
    akhir, sisa, bendera = len(out) + n, 1, 0
    while len(out) < akhir:
        sisa -= 1
        bendera >>= 1
        if sisa == 0:
            sisa, bendera = 8, src[p]
            p += 1
        if bendera & 1:
            out.append(src[p])
            p += 1
            continue
        t1 = src[p] | (src[p + 1] & 15) << 8
        t2 = src[p + 1] >> 4
        if t2 < 15:                       # salin dari belakang
            p += 2
            for _ in range(t2 + 3):
                out.append(out[-t1])
            continue
        if t1 < 256:                      # pengulangan panjang
            byte, jumlah = src[p + 2], t1 + 19
            p += 3
        else:                             # pengulangan pendek
            byte, jumlah = t1 & 255, (t1 >> 8) + 3
            p += 2
        out.extend([byte] * jumlah)


def buka_slz(src):
    """SLZ tipe 2 (LZSS + RLE, per potongan)."""
    if src[:4] != b"SLZ\x02":
        sys.exit("bukan SLZ tipe 2")
    besar = struct.unpack_from("<I", src, 12)[0]
    p = struct.unpack_from("<I", src, 20)[0]
    potong = src[25] << 10
    out = bytearray()
    while len(out) < besar:
        n = min(potong, besar - len(out))
        c = struct.unpack_from("<H", src, p)[0] or n
        p += 2
        if c == n:
            out += src[p:p + n]
        else:
            lz(src, p, out, n)
        p += c
    return bytes(out)


def unswizzle(b, baris):
    tinggi = len(b) // baris // 8 * 8
    out = bytearray(baris * tinggi)
    i = 0
    for by in range(tinggi // 8):
        for bx in range(baris // 16):
            for y in range(8):
                o = (by * 8 + y) * baris + bx * 16
                out[o:o + 16] = b[i:i + 16]
                i += 16
    return bytes(out)


def png(nama, lebar, tinggi, piksel):
    def blok(jenis, isi):
        return (struct.pack(">I", len(isi)) + jenis + isi
                + struct.pack(">I", zlib.crc32(jenis + isi)))
    mentah = b"".join(b"\0" + piksel[y * lebar:(y + 1) * lebar]
                      for y in range(tinggi))
    with open(nama, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n"
                + blok(b"IHDR", struct.pack(">IIBBBBB", lebar, tinggi, 8, 0, 0, 0, 0))
                + blok(b"IDAT", zlib.compress(mentah))
                + blok(b"IEND", b""))


def main():
    ap = argparse.ArgumentParser(description="Penampil huruf/tekstur PSP")
    angka = lambda s: int(s, 0)
    ap.add_argument("berkas")
    ap.add_argument("--daftar", action="store_true", help="daftar aset SLZ di berkas")
    ap.add_argument("--alamat", type=angka, default=0)
    ap.add_argument("--lebar", type=angka, default=512)
    ap.add_argument("--tinggi", type=angka, default=256)
    ap.add_argument("--fmt", choices=("t4", "t8"), default="t4")
    ap.add_argument("--swizzle", action="store_true", help="data tersusun swizzle")
    ap.add_argument("--slz", action="store_true", help="buka kompresi SLZ dulu")
    ap.add_argument("--lompat", type=angka, default=0, help="lewati N byte (setelah SLZ)")
    ap.add_argument("-o", "--keluaran", default="huruf.png")
    a = ap.parse_args()
    data = open(a.berkas, "rb").read()

    if a.daftar:
        i = data.find(b"SLZ")
        while i >= 0:
            if i + 32 <= len(data) and 1 <= data[i + 3] <= 4:
                di = i
                if len(data) == UKURAN_DUMP:
                    di = 0x04000000 + i if i < VRAM else 0x08000000 + i - VRAM
                padat, besar = struct.unpack_from("<II", data, i + 8)
                print("0x%08X tipe %d: %d -> %d byte" % (di, data[i + 3], padat, besar))
            i = data.find(b"SLZ", i + 1)
        return

    p = posisi(data, a.alamat)
    baris = a.lebar // 2 if a.fmt == "t4" else a.lebar
    perlu = baris * a.tinggi
    sumber = buka_slz(data[p:]) if a.slz else data[p:p + a.lompat + perlu]
    b = sumber[a.lompat:a.lompat + perlu]
    if a.swizzle:
        b = unswizzle(b, baris)
    if a.fmt == "t4":
        px = bytearray(len(b) * 2)
        px[0::2] = bytes((x & 15) * 17 for x in b)
        px[1::2] = bytes((x >> 4) * 17 for x in b)
    else:
        px = bytearray(b)
    tinggi = len(px) // a.lebar
    if not tinggi:
        sys.exit("tidak ada data untuk ditampilkan")
    png(a.keluaran, a.lebar, tinggi, bytes(px[:a.lebar * tinggi]))
    print("tersimpan: %s (%dx%d)" % (a.keluaran, a.lebar, tinggi))


if __name__ == "__main__":
    main()
