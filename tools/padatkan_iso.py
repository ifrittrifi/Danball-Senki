#!/usr/bin/env python3
"""Kecilkan ISO PSP: buang PSP_GAME/INSDIR/INSDATA.DNS (data install, opsional)
dan semua ruang mati (mis. salinan CPK lama sisa terjemah.py).

    python3 padatkan_iso.py masuk.iso keluar.iso

ISO masukan hanya dibaca. Urutan file di disc dan isi file lain tidak berubah.
Hanya butuh Python 3 (bisa di Termux); perlu ruang kosong sebesar ISO hasil.
"""
import os, shutil, struct, sys

S = 2048
BUANG = "PSP_GAME/INSDIR/INSDATA.DNS"


def le(b, o):
    return struct.unpack_from("<I", b, o)[0]


def dua(n):
    """Angka 32-bit format ISO9660: little-endian lalu big-endian."""
    return struct.pack("<I", n) + struct.pack(">I", n)


def sektor(n):
    return (n + S - 1) // S


def baca(f, lba, n):
    f.seek(lba * S)
    b = f.read(n)
    if len(b) != n:
        sys.exit("ISO terpotong atau rusak (sektor %d)" % lba)
    return b


def telusuri(f, akar):
    """Kembalikan (folder, berkas, dibuang). folder: {lba: (ukuran, [record])};
    berkas: [(lba, jumlah sektor, ukuran)]."""
    folder, berkas, dibuang = {}, [], 0
    antre = [(le(akar, 2), le(akar, 10), "")]
    while antre:
        lba, n, jalur = antre.pop()
        if lba in folder:
            continue
        data, i, daftar = baca(f, lba, n), 0, []
        while i < n:
            l = data[i]
            if not l:
                i = (i // S + 1) * S
                continue
            r = bytearray(data[i:i + l])
            i += l
            if len(r) != l or l < 34 or r[26] or r[27]:
                sys.exit("record direktori tidak didukung di /%s" % jalur)
            nama = bytes(r[33:33 + r[32]])
            if nama not in (b"\0", b"\1"):
                teks = jalur + nama.decode("latin1").split(";")[0].rstrip(".")
                if r[25] & 2:
                    antre.append((le(r, 2), le(r, 10), teks + "/"))
                elif teks.upper() == BUANG:
                    dibuang += le(r, 10)
                    continue
                else:
                    berkas.append((le(r, 2), r[1] + sektor(le(r, 10)), le(r, 10)))
            daftar.append(r)
        folder[lba] = (n, daftar)
    return folder, berkas, dibuang


def padatkan(f, g):
    awal, pvd, n = None, None, 16
    while True:
        d = baca(f, n, S)
        if d[1:6] != b"CD001":
            break
        if d[0] == 1 and pvd is None:
            pvd, awal = bytearray(d), n
        elif d[0] in (0, 2):
            sys.exit("ISO punya deskriptor boot/Joliet: tidak didukung")
        n += 1
        if d[0] == 255:
            break
    if pvd is None:
        sys.exit("bukan berkas ISO (CSO/CHD harus diubah ke ISO dulu)")
    if struct.unpack_from("<H", pvd, 128)[0] != S:
        sys.exit("ukuran blok bukan 2048")

    folder, berkas, dibuang = telusuri(f, pvd[156:190])

    # Path table: (offset di PVD, big-endian?, lba lama)
    ukuran_pt, tabel = le(pvd, 132), []
    for di, besar in ((140, False), (144, False), (148, True), (152, True)):
        lba = struct.unpack_from(">I" if besar else "<I", pvd, di)[0]
        if lba and ukuran_pt:
            tabel.append((di, besar, lba))

    # Semua daerah yang dipakai; yang tumpang tindih (file berbagi sektor) digabung.
    pakai = [(lba, sektor(u)) for lba, (u, _) in folder.items()]
    pakai += [(lba, sektor(ukuran_pt)) for _, _, lba in tabel]
    pakai += [(lba, k) for lba, k, _ in berkas if k]
    blok = []                                   # [awal lama, akhir lama]
    for lba, k in sorted(pakai):
        if blok and lba < blok[-1][1]:
            blok[-1][1] = max(blok[-1][1], lba + k)
        else:
            blok.append([lba, lba + k])
    if blok[0][0] <= awal:
        sys.exit("tata letak ISO tidak dikenal")

    # Sektor sebelum daerah pertama (area sistem dan deskriptor) dipertahankan.
    kepala = blok[0][0]
    peta, baru = {}, kepala                     # sektor lama -> sektor baru
    for a, z in blok:
        peta[a] = baru
        baru += z - a
    total = baru

    def pindah(lba):
        for a, z in blok:
            if a <= lba < z:
                return peta[a] + lba - a
        return kepala                           # file kosong: lokasinya bebas

    perlu = total * S
    if shutil.disk_usage(os.path.dirname(os.path.abspath(g.name))).free < perlu:
        sys.exit("ruang kosong kurang: perlu %.0f MB" % (perlu / 1e6))

    # Salin isi apa adanya, lalu tulis ulang metadata di atasnya.
    for a, z in [[0, kepala]] + blok:
        f.seek(a * S)
        sisa = (z - a) * S
        while sisa:
            b = f.read(min(sisa, 1 << 20))
            if not b:                           # sektor terakhir tidak utuh
                if sisa >= S:
                    sys.exit("ISO terpotong (sektor %d)" % (z - 1))
                b = bytes(sisa)
            g.write(b)
            sisa -= len(b)

    for lba, (u, daftar) in folder.items():
        isi = bytearray()
        for r in daftar:
            r[2:10] = dua(pindah(le(r, 2)))
            if len(isi) % S + len(r) > S:       # record tidak boleh lintas sektor
                isi += bytes(-len(isi) % S)
            isi += r
        g.seek(pindah(lba) * S)
        g.write(isi + bytes(sektor(u) * S - len(isi)))

    for di, besar, lba in tabel:
        t = bytearray(baca(f, lba, ukuran_pt))
        i, bentuk = 0, ">I" if besar else "<I"
        while i + 8 <= len(t) and t[i]:
            lama = struct.unpack_from(bentuk, t, i + 2)[0]
            struct.pack_into(bentuk, t, i + 2, pindah(lama))
            i += 8 + t[i] + (t[i] & 1)
        g.seek(pindah(lba) * S)
        g.write(t)
        struct.pack_into(bentuk, pvd, di, pindah(lba))

    pvd[80:88] = dua(total)
    pvd[158:166] = dua(pindah(le(pvd, 158)))
    g.seek(awal * S)
    g.write(pvd)
    return total * S, dibuang


def main():
    if len(sys.argv) != 3:
        sys.exit("pakai: python3 padatkan_iso.py masuk.iso keluar.iso")
    masuk, keluar = sys.argv[1:]
    sementara = keluar + ".part"
    for p in (keluar, sementara):
        if os.path.lexists(p):
            sys.exit("%s sudah ada; hapus dulu atau pakai nama lain" % p)
    with open(masuk, "rb") as f:
        try:
            with open(sementara, "xb") as g:
                hasil, dibuang = padatkan(f, g)
            os.replace(sementara, keluar)
        except BaseException:
            if os.path.exists(sementara):
                os.remove(sementara)
            raise
        lama = os.fstat(f.fileno()).st_size
    if dibuang:
        print("INSDATA.DNS dibuang: %.1f MB" % (dibuang / 1e6))
    else:
        print("INSDATA.DNS tidak ada di ISO ini; hanya ruang mati yang dibuang")
    print("selesai: %.1f MB -> %.1f MB (hemat %.1f MB) -> %s"
          % (lama / 1e6, hasil / 1e6, (lama - hasil) / 1e6, keluar))


if __name__ == "__main__":
    main()
