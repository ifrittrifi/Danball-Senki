#!/usr/bin/env python3
"""Pasang terjemahan Inggris ke ISO Danball Senki W (NPJH50618) milikmu.

    python3 terjemah.py [--eboot EBOOT.elf] "asli.iso" "Danball-Senki.iso" [inggris.tsv]

--eboot: EBOOT terdekripsi; dipasang ke ISO dengan perbaikan crash kotak teks.

--aman: blok teks tidak boleh membesar di memori (sebagian kalimat tetap Jepang).

inggris.tsv (bawaan: di samping skrip ini) berisi `kunci<TAB>teks Inggris`; kunci adalah
sidik teks Jepang aslinya, jadi berkas itu tidak memuat teks game.
ISO asli hanya dibaca; hasilnya berkas baru (perlu ruang kosong kira-kira 3 GB).
Cukup Python 3, tanpa pustaka tambahan (bisa di Termux).
"""
import hashlib
import os
import re
import shutil
import struct
import sys
import zlib


def rng(a,b,skip=''): return ''.join(chr(c) for c in range(ord(a),ord(b)+1) if chr(c) not in skip)
TAB=(' %&\'()*+,-./0123456789:=?'+rng('A','Z')+'_'+rng('a','z')+'±—”…ⅠⅡⅢⅣⅤ♪\u3000、。「」『』'+rng('Ａ','Ｚ')+
     rng('ぁ','ん','ゐゑ')+rng('ァ','ヶ','ヰヱ')+'・ー/()<>?[]~')
assert len(TAB)==297,len(TAB)

def utf_dec(b):
    m=0x655f; o=bytearray(b)
    for i in range(len(o)):
        o[i]^=m&0xff; m=(m*0x4115)&0xffffffff
    return bytes(o)
def utf(b):
    if b[:4]!=b'@UTF': b=utf_dec(b)
    assert b[:4]==b'@UTF', b[:8]
    ro,so,do,_,ncol,rlen,nrow=struct.unpack_from('>IIIIHHI',b,8)
    base=8; strs=b[base+so:]
    S=lambda o: strs[o:strs.index(b'\0',o)].decode('utf-8','replace')
    cols=[]; p=0x20
    for i in range(ncol):
        fl=b[p]; name=S(struct.unpack_from('>I',b,p+1)[0]); p+=5
        const=None
        if fl&0x20: const,p=val(b,p,fl&15,S,base+do)
        cols.append((fl,name,const))
    rows=[]
    for r in range(nrow):
        p=base+ro+r*rlen; row={}; pos={}
        for fl,name,const in cols:
            if fl&0x40:
                pos[name]=p
                row[name],p=val(b,p,fl&15,S,base+do)
            else: row[name]=const
        row["_pos"]=pos
        rows.append(row)
    return rows
def val(b,p,t,S,do):
    F={0:'B',1:'b',2:'H',3:'h',4:'I',5:'i',6:'Q',7:'q',8:'f'}
    if t in F: f='>'+F[t]; return struct.unpack_from(f,b,p)[0], p+struct.calcsize(f)
    if t==10: return S(struct.unpack_from('>I',b,p)[0]), p+4
    o,n=struct.unpack_from('>II',b,p); return b[do+o:do+o+n], p+8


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


HIRA=rng('ぁ','ん','ゎゐゑ')
def dec(b, pisah=""):
    s=''; i=0; furi=None
    while i<len(b):
        c=b[i]
        if c&0x80 and i+1<len(b):
            g=(b[i+1]<<7)|(c&0x7F); i+=2
            if g==16400: furi=''; s+='{'; continue
            if g==16401: s+='|'+(furi or '')+'}'; furi=None; continue
            if g==16384: s+='\\n'; continue
            if g==16390: s+='\\p'; continue
            if g>=16384: s+='<%d>'%(g-16384); continue
            s+=TAB[g-1] if 1<=g<=297 else '◇%d%s'%(g,pisah)
        else:
            i+=1
            if furi is not None:
                if c: furi+=HIRA[c-1] if c<=len(HIRA) else '?'
            elif c==0: s+='$'
            else: s+='<x%02x>'%c
    return s


def kunci(pesan):
    t = re.sub("◇\\d+", "◇", dec(pesan).rstrip("$"))
    return hashlib.sha1(t.encode()).hexdigest()[:12]


def sidik_huruf(raw, huruf, g):
    """Sidik bitmap satu huruf kanji (nomor ◇ berbeda antarberkas, bentuknya tidak)."""
    gly = struct.unpack_from("<I", raw, 0x38)[0]
    lebar, tinggi = struct.unpack_from("<II", raw, 0x70)
    u0, v0, u1, v1 = struct.unpack_from("<4f", raw, 16 + gly + 4 + 20 * (g - 301))
    awal = len(huruf) - lebar * tinggi // 2
    x0, x1 = round(u0 * lebar), round(u1 * lebar)
    bit = bytearray((huruf[awal + y * lebar // 2 + x // 2] >> (x % 2 * 4) & 3) >= 2
                    for y in range(round(v0 * tinggi), round(v1 * tinggi)) for x in range(x0, x1))
    return hashlib.sha1(bytes((x1 - x0,)) + bit).hexdigest()[:10]


def kunci_huruf(pesan, raw, huruf):
    def ganti(m):
        g = int(m[1])
        return "◇" + (sidik_huruf(raw, huruf, g) if g > 300 else m[1])
    t = re.sub("◇(\\d+);", ganti, dec(pesan, ";").rstrip("$"))
    return "#" + hashlib.sha1(t.encode()).hexdigest()[:12]


def cari(kamus, pesan, raw, huruf):
    """Terjemahan satu pesan: kunci huruf (#), lalu kunci tepat (=), lalu kunci lama."""
    lama = kunci(pesan)
    # baris "#<kunci lama>" menandai pesan yang harus dibedakan lewat bentuk hurufnya
    if huruf is not None and "#" + lama in kamus:
        try:
            en = kamus.get(kunci_huruf(pesan, raw, huruf()))
        except (struct.error, IndexError):
            en = None
        if en is not None:
            return en
    tepat = "=" + hashlib.sha1(dec(pesan).rstrip("$").encode()).hexdigest()[:12]
    return kamus.get(tepat, kamus.get(lama))


def enc(s):
    """Teks Inggris -> byte game. \\n = baris baru, \\p = halaman baru."""
    out = bytearray()
    s = s.replace("®", "(R)").replace("é", "e")          # huruf yang tidak ada di TAB
    for bagian in re.split(r"(\\[np])", s):
        if bagian == "\\n":
            out += b"\x80\x80"
        elif bagian == "\\p":
            out += bytes((0x80 | 6, 0x80))
        else:
            for c in bagian:
                c = {'"': "”", "'": "'", "!": None, "’": "'", ";": ",", " ": " "}.get(c, c)
                g = 289 if c is None else TAB.find(c) + 1
                if g == 0:
                    g = TAB.find("?") + 1
                out += bytes((0x80 | (g & 127), g >> 7))
    return bytes(out) + b"\0"


def pack(src):
    n=len(src); runs=[1]*n
    for i in range(n-2,-1,-1):
        if src[i]==src[i+1]: runs[i]=runs[i+1]+1
    head={}; best=[(0,0)]*n
    for i in range(n):
        k=src[i:i+3]; bl=bd=0
        if len(k)==3:
            for j in head.get(k,())[:-49:-1]:
                if i-j>4095: break
                l=3
                while l<17 and i+l<n and src[j+l]==src[i+l]: l+=1
                if l>bl: bl,bd=l,i-j
                if l==17: break
            head.setdefault(k,[]).append(i)
        best[i]=(bl,bd)
    cost=[0]*(n+1); ch=[None]*n
    for i in range(n-1,-1,-1):
        c=(9+cost[i+1],('L',1))
        bl,bd=best[i]
        for l in range(3,bl+1): c=min(c,(17+cost[i+l],('M',l,bd)))
        r=runs[i]
        for l in range(4,min(r,18)+1): c=min(c,(17+cost[i+l],('S',l)))
        for l in range(19,min(r,274)+1): c=min(c,(25+cost[i+l],('R',l)))
        cost[i],ch[i]=c
    out=bytearray(); i=0; k=8; at=0
    while i<n:
        if k==8: at=len(out); out.append(0); k=0
        t=ch[i]
        if t[0]=='L': out[at]|=1<<k; out.append(src[i])
        elif t[0]=='M': l,d=t[1],t[2]; out+=bytes((d&255,(d>>8)|((l-3)<<4)))
        elif t[0]=='S': out+=bytes((src[i],0xF0|(t[1]-3)))
        else: out+=bytes((t[1]-19,0xF0,src[i]))
        i+=t[1]; k+=1
    return bytes(out)


def chunks(data):
    """Isi file MRON: daftar (tag, ukuran terbuka, posisi)."""
    if data[:8] != b"MRON3.00":
        return []
    n = struct.unpack_from("<I", data, 8)[0]
    return [(data[32 + 32 * k:36 + 32 * k],) + struct.unpack_from("<II", data, 40 + 32 * k)
            for k in range(n)]


def pesan_rmd(raw):
    """(posisi entri, id, posisi teks) tiap pesan, dan isi tiap posisi teks."""
    tbl, txt, gly = struct.unpack_from("<3I", raw, 0x30)
    ent = [(16 + tbl + 16 * j,) + struct.unpack_from("<II", raw, 16 + tbl + 16 * j)
           for j in range((txt - tbl) // 16)]
    ent = [e for e in ent if e[1]]
    offs = sorted({e[2] for e in ent})
    area = bytes(raw[16 + txt:16 + gly])
    used = len(area.rstrip(b"\0")) + 1
    isi = {o: area[o:(offs[j + 1] if j + 1 < len(offs) else used)] for j, o in enumerate(offs)}
    return ent, isi


AMAN = False
UJI = None          # "kemas" / "pendek" / "baris": versi uji untuk mencari penyebab crash


def baris(pesan):
    n, i = 1, 0
    while i < len(pesan):
        if pesan[i] & 0x80:
            n += pesan[i:i + 2] == b"\x80\x80"
            i += 2
        elif pesan[i] == 0:
            break
        else:
            i += 1
    return n


def susun_ulang(raw, kamus, hitung, huruf=None):
    """Ganti pesan yang ada di kamus. Bagian teks diperbesar bila perlu."""
    tbl, txt, gly = struct.unpack_from("<3I", raw, 0x30)
    if not tbl < txt <= gly <= len(raw) - 16:
        return None
    ent, isi = pesan_rmd(raw)
    calon = {}
    for o, m in isi.items():
        try:
            en = cari(kamus, m, raw, huruf)
        except IndexError:
            en = None
        if en is not None:
            calon[o] = enc(en)
    if UJI == "kemas":          # teks tetap asli, hanya dikompres ulang
        hitung[0] += len(calon)
        return bytes(raw) if calon else None
    if UJI == "pendek":         # tiap pesan tidak boleh lebih panjang dari aslinya
        calon = {o: e for o, e in calon.items() if len(e) <= len(isi[o])}
    if UJI == "baris":          # jumlah baris tidak boleh lebih dari aslinya
        calon = {o: e for o, e in calon.items() if baris(e) <= baris(isi[o])}
    if AMAN:
        # Blok teks tidak boleh membesar: pakai dulu yang paling hemat tempat,
        # sisanya dibiarkan bahasa Jepang.
        pakai = sum(map(len, isi.values()))
        muat = {}
        for o in sorted(calon, key=lambda o: len(calon[o]) - len(isi[o])):
            beda = len(calon[o]) - len(isi[o])
            if beda <= 0 or pakai + beda <= gly - txt:
                muat[o] = calon[o]
                pakai += beda
        calon = muat
    baru = {o: calon.get(o, m) for o, m in isi.items()}
    ganti = len(calon)
    if not ganti:
        return None
    hitung[0] += ganti
    raw = bytearray(raw)
    blob, di = bytearray(), {}
    for at, _, o in ent:
        if o not in di:
            di[o] = len(blob)
            blob += baru[o]
        struct.pack_into("<I", raw, at + 4, di[o])
    tambah = max(0, (len(blob) - (gly - txt) + 15) & ~15)
    ruang = gly - txt + tambah
    hasil = raw[:16 + txt] + blob + bytes(ruang - len(blob)) + raw[16 + gly:]
    if tambah:
        for pos in (4, 12, 0x38, 0x3C, 0x40):
            v = struct.unpack_from("<I", hasil, pos)[0]
            if v >= gly:
                struct.pack_into("<I", hasil, pos, v + tambah)
        for pos in (0x48, 0x4C, 0x68):      # juga menunjuk ke blok gly
            v = struct.unpack_from("<I", hasil, pos)[0]
            if gly <= v < len(raw) - 16:
                struct.pack_into("<I", hasil, pos, v + tambah)
    return bytes(hasil)


# Data Seeker Board (nama, tag, judul quest). Kotaknya hanya muat 7-10 huruf;
# teks Inggris meluber sampai game crash, jadi berkas ini tidak diterjemahkan.
BIARKAN = {("DA2File_psp_ins.cpk", 13010)}
# SeekFile yang teksnya aman diterjemahkan: panduan di bawah layar lapangan.
TEKS_SEEK = {("DA2File_psp_ins.cpk", 1107)}


GAMBAR = {}        # sidik gambar asli -> piksel baru (dimampatkan zlib), lihat muat_gambar


def muat_gambar(path):
    """Paket gambar: "DSWG", lalu per gambar: sidik 12 huruf, u32 panjang, piksel (zlib)."""
    b = open(path, "rb").read()
    if b[:4] != b"DSWG":
        sys.exit("bukan paket gambar: " + path)
    i = 4
    while i < len(b):
        n = struct.unpack_from("<I", b, i + 12)[0]
        GAMBAR[b[i:i + 12].decode("ascii")] = b[i + 16:i + 16 + n]
        i += 16 + n


def ganti_gambar(d):
    """Isi chunk baru (belum dimampatkan) bila gambarnya ada di paket."""
    isi = GAMBAR.get(hashlib.sha1(d).hexdigest()[:12])
    if isi is None:
        return None
    raw = buka_slz(d)
    baru = zlib.decompress(isi)
    assert len(baru) < len(raw)
    return raw[:-len(baru)] + baru


def kemas_slz(d, raw):
    """Chunk SLZ tipe 2 baru dengan kepala milik chunk asli."""
    potong = d[25] << 10                      # SLZ dipecah per potongan 64 KB
    blok = bytearray()
    for a in range(0, len(raw), potong):
        bagian = raw[a:a + potong]
        padat = pack(bagian)
        padat += bytes(len(padat) & 1)        # potongan harus genap (dibaca u16)
        if len(padat) >= len(bagian):
            padat = bagian
        blok += struct.pack("<H", len(padat) & 0xFFFF) + padat
    kepala = bytearray(d[:32])
    struct.pack_into("<I", kepala, 8, len(blok))
    struct.pack_into("<I", kepala, 12, len(raw))
    hasil = bytes(kepala) + blok
    assert buka_slz(hasil) == raw
    return hasil


def susun_mron(data, kamus, hitung):
    """File MRON baru, atau None bila tidak ada teks yang diganti."""
    semua = chunks(data)
    urut = sorted(range(len(semua)), key=lambda k: semua[k][2])
    isi, ubah = [None] * len(semua), False
    font = None                     # tekstur huruf (TDMR) mendahului teksnya (-DMR)
    for j, k in enumerate(urut):
        tag, besar, off = semua[k]
        d = data[off:off + besar]
        if d[:4] in (b"SLZ\x01", b"SLZ\x02", b"SLZ\x03"):
            d = data[off:off + 32 + struct.unpack_from("<I", data, off + 8)[0]]
        elif d[:3] == b"SLZ":
            d = data[off:semua[urut[j + 1]][2] if j + 1 < len(urut) else len(data)]
        isi[k] = d
        if d[:4] == b"MRON":                  # arsip di dalam arsip
            anak = susun_mron(d, kamus, hitung)
            if anak is not None:
                isi[k], semua[k], ubah = anak, (tag, len(anak), off), True
            continue
        if d[:4] != b"SLZ\x02":
            continue
        if tag == b"TDMR":
            font = d
        if tag == b"-DMR":
            raw = susun_ulang(buka_slz(d), kamus, hitung,
                              None if font is None else lambda f=font: buka_slz(f))
        elif tag in (b"GAMI", b"RGMI", b"TDMR", b"HSEM") and GAMBAR:
            raw = ganti_gambar(d)
        else:
            continue
        if raw is None:
            continue
        isi[k] = kemas_slz(d, raw)
        semua[k], ubah = (tag, len(raw), off), True
    if not ubah:
        return None
    out = bytearray(data[:32 + 32 * len(semua)])
    for k in urut:
        out += bytes(-len(out) % 16)
        struct.pack_into("<II", out, 40 + 32 * k, semua[k][1], len(out))
        out += isi[k]
    return bytes(out)


def susun_seek(data, kamus, hitung, teks=False):
    """SeekFile: MRON dalam petak 2048 byte, serta gambar yang tertanam.

    teks=True hanya untuk panduan lapangan (lihat TEKS_SEEK). Teks Seeker Board
    (nama, tag) sengaja dibiarkan asli: kotaknya hanya muat sekitar 7-10 huruf
    dan teks Inggris meluber sampai game crash.
    """
    out, ubah = bytearray(data), False
    for p in range(2048, len(data), 2048) if teks else ():
        if data[p:p + 4] != b"MRON":
            continue
        dulu = hitung[0]
        d = susun_mron(data[p:p + 2048], kamus, hitung)
        if d is None:
            continue
        if len(d.rstrip(b"\0")) > 2048:       # tidak muat di petaknya: biarkan asli
            hitung[0] = dulu
            continue
        out[p:p + 2048] = d[:2048] + bytes(max(0, 2048 - len(d)))
        ubah = True
    # Gambar (judul menu, kartu bab) tertanam langsung sebagai blok SLZ.
    p = data.find(b"SLZ\x02") if GAMBAR else -1
    while p >= 0:
        n = 32 + struct.unpack_from("<I", data, p + 8)[0]
        d = data[p:p + n]
        raw = ganti_gambar(d)
        if raw is not None:
            baru = kemas_slz(d, raw)
            muat = n                          # boleh memakai isian nol sisa petaknya
            akhir = p - p % 2048 + 2048
            if data[p - 64:p - 60] == b"MRON" and p + n <= akhir and not any(data[p + n:akhir]):
                muat = akhir - p
            if len(baru) <= muat:
                out[p:p + muat] = baru + bytes(muat - len(baru))
                ubah = True
            else:
                print("gambar tidak muat, dibiarkan asli (%d > %d)" % (len(baru), muat))
        p = data.find(b"SLZ\x02", p + 4)
    return bytes(out) if ubah else None


class Iso:
    def __init__(self, f, arsip):
        self.f = f
        if self.baca(16 * 2048 + 1, 5) != b"CD001":
            sys.exit("bukan berkas ISO (CSO/CHD harus diubah ke ISO dulu)")
        akar = self.baca(16 * 2048, 2048)[156:190]
        cur = (struct.unpack_from("<I", akar, 2)[0], struct.unpack_from("<I", akar, 10)[0], 0)
        for nama in ("PSP_GAME", "USRDIR", arsip):
            cur = next((v[1:] for v in self.isi_folder(*cur[:2]) if v[0] == nama), None)
            if not cur:
                sys.exit("%s tidak ada di ISO ini" % nama)
        self.base, self.ukuran, self.catatan = cur[0] * 2048, cur[1], cur[2]
        h = utf(self.baca(self.base + 16, 2048))[0]
        self.kepala = bytearray(self.baca(self.base, h["ContentOffset"]))
        self.awal = h["ContentOffset"]
        self.itoc_at = h["ItocOffset"] + 16
        blob = self.kepala[self.itoc_at:h["ItocOffset"] + h["ItocSize"]]
        self.terkunci = blob[:4] != b"@UTF"
        self.itoc = bytearray(utf_dec(bytes(blob)) if self.terkunci else blob)
        luar = utf(bytes(self.itoc))[0]
        self.baris = {}
        for k in ("DataL", "DataH"):
            if not luar.get(k):
                continue
            geser = bytes(self.itoc).index(luar[k])
            for r in utf(luar[k]):
                r["_geser"], r["_lebar"] = geser, 2 if k == "DataL" else 4
                self.baris[r["ID"]] = r
        p, self.letak = self.awal, {}
        for i in sorted(self.baris):
            n = self.baris[i]["FileSize"]
            self.letak[i] = (p, n)
            p += (n + 2047) // 2048 * 2048

    def baca(self, o, n):
        self.f.seek(o)
        return self.f.read(n)

    def isi_folder(self, lba, n):
        b, i = self.baca(lba * 2048, n), 0
        while i < len(b):
            l = b[i]
            if not l:
                i = (i // 2048 + 1) * 2048
                continue
            r = b[i:i + l]
            yield (r[33:33 + r[32]].decode("latin1").split(";")[0],
                   struct.unpack_from("<I", r, 2)[0], struct.unpack_from("<I", r, 10)[0],
                   lba * 2048 + i)
            i += l

    def file(self, i):
        p, n = self.letak[i]
        return self.baca(self.base + p, n)

    def ganti_ukuran(self, i, n):
        r = self.baris[i]
        if r["_lebar"] == 2 and n > 0xFFFF:
            sys.exit("file %d melewati 64 KB: belum didukung" % i)
        for nama in ("FileSize", "ExtractSize"):
            at = r["_geser"] + r["_pos"][nama]
            self.itoc[at:at + r["_lebar"]] = n.to_bytes(r["_lebar"], "big")

    def kepala_baru(self):
        blob = utf_dec(bytes(self.itoc)) if self.terkunci else bytes(self.itoc)
        k = bytearray(self.kepala)
        k[self.itoc_at:self.itoc_at + len(blob)] = blob
        return bytes(k)


def pasang(asal, hasil, kamus):
    with open(asal, "rb") as f:
        hitung, kerja = [0], []
        for nama in ("DA2File_psp.cpk", "DA2File_psp_ins.cpk"):
            iso = Iso(f, nama)
            baru = {}
            for urut, i in enumerate(sorted(iso.letak)):
                if urut % 500 == 0:
                    print("menerjemahkan %s: %d/%d" % (nama, urut, len(iso.letak)), flush=True)
                p, n = iso.letak[i]
                if (nama, i) in BIARKAN:
                    continue
                if iso.baca(iso.base + p, 4) == b"Seek":
                    d = susun_seek(iso.file(i), kamus, hitung, (nama, i) in TEKS_SEEK)
                elif iso.baca(iso.base + p, 4) == b"MRON":
                    d = susun_mron(iso.file(i), kamus, hitung)
                else:
                    continue
                if d is not None:
                    baru[i] = d
            muat = all((len(d) + 2047) // 2048 == (iso.letak[i][1] + 2047) // 2048
                       for i, d in baru.items())
            for i, d in baru.items():
                iso.ganti_ukuran(i, len(d))
            kerja.append((iso, baru, muat))
        print("menyalin ISO, tunggu beberapa menit...", flush=True)
        shutil.copyfile(asal, hasil)
        with open(hasil, "r+b") as g:
            for iso, baru, muat in kerja:
                if muat:
                    g.seek(iso.base)
                    g.write(iso.kepala_baru())
                    for i, d in baru.items():
                        p, n = iso.letak[i]
                        g.seek(iso.base + p)
                        g.write(d + bytes(-len(d) % 2048))
                    continue
                # Ada file yang tumbuh melewati sektornya: susun CPK baru di ujung ISO.
                print("menyusun ulang arsip...", flush=True)
                g.seek(0, 2)
                g.write(bytes(-g.tell() % 2048))
                base = g.tell()
                g.write(iso.kepala_baru())
                for i in sorted(iso.letak):
                    d = baru[i] if i in baru else iso.file(i)
                    g.write(d + bytes(-len(d) % 2048))
                akhir = g.tell()
                ukuran = akhir - base
                g.seek(iso.catatan + 2)
                g.write(struct.pack("<I", base // 2048) + struct.pack(">I", base // 2048)
                        + struct.pack("<I", ukuran) + struct.pack(">I", ukuran))
                g.seek(16 * 2048 + 80)
                g.write(struct.pack("<I", akhir // 2048) + struct.pack(">I", akhir // 2048))
    print("selesai: %d pesan diganti di %d file -> %s"
          % (hitung[0], sum(len(b) for _, b, _ in kerja), hasil))


def pasang_eboot(iso, elf_path):
    """Pasang EBOOT terdekripsi (ELF) berisi perbaikan kapasitas teks ke dalam ISO."""
    elf = bytearray(open(elf_path, "rb").read())
    if elf[:4] != b"\x7fELF":
        raise SystemExit("--eboot harus EBOOT yang sudah didekripsi (diawali ELF)")
    phoff = struct.unpack_from("<I", elf, 28)[0]
    off, vaddr = struct.unpack_from("<II", elf, phoff + 4)
    at = off + 0x08939768 - vaddr
    lama = struct.unpack_from("<I", elf, at)[0]
    if lama not in (0x30B100FF, 0x34B10080):
        raise SystemExit("EBOOT ini bukan versi 1.02 yang dikenal; tidak diubah")
    struct.pack_into("<I", elf, at, 0x34B10080)        # ori $s1, $a1, 0x80
    with open(iso, "r+b") as f:
        def baca(pos, n):
            f.seek(pos)
            return f.read(n)

        rec_pos = 16 * 2048 + 156
        rec = baca(rec_pos, 34)
        for nama in (b"PSP_GAME", b"SYSDIR", b"EBOOT.BIN"):
            ext, size = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0]
            d, i = baca(ext * 2048, size), 0
            while i < len(d):
                n = d[i]
                if not n:
                    i = (i // 2048 + 1) * 2048
                    continue
                if d[i + 33:i + 33 + d[i + 32]].split(b";")[0] == nama:
                    rec_pos, rec = ext * 2048 + i, d[i:i + n]
                    break
                i += n
            else:
                raise SystemExit("%s tidak ada di ISO" % nama.decode())
        ext, size = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0]
        if len(elf) > (size + 2047) // 2048 * 2048:
            raise SystemExit("EBOOT pengganti lebih besar dari aslinya")
        f.seek(ext * 2048)
        f.write(elf)
        f.seek(rec_pos + 10)
        f.write(struct.pack("<I", len(elf)) + struct.pack(">I", len(elf)))
    print("EBOOT dengan perbaikan teks dipasang")


def main():
    global AMAN, UJI
    eboot = None
    if "--eboot" in sys.argv:
        i = sys.argv.index("--eboot")
        eboot = sys.argv[i + 1]
        del sys.argv[i:i + 2]
    for nama in ("kemas", "pendek", "baris"):
        if "--uji-" + nama in sys.argv:
            sys.argv.remove("--uji-" + nama)
            UJI = nama
    if "--aman" in sys.argv:
        sys.argv.remove("--aman")
        AMAN = True
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    asal, hasil = sys.argv[1], sys.argv[2]
    tsv = sys.argv[3] if len(sys.argv) == 4 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "inggris.tsv")
    if os.path.exists(hasil):
        sys.exit("berkas hasil sudah ada: " + hasil)
    with open(tsv, encoding="utf-8") as f:
        kamus = dict(l.rstrip("\n").split("\t", 1) for l in f if "\t" in l)
    pak = os.path.join(os.path.dirname(os.path.abspath(__file__)), "gambar.pak")
    if os.path.exists(pak):
        muat_gambar(pak)
        print("paket gambar: %d gambar" % len(GAMBAR))
    pasang(asal, hasil, kamus)
    if eboot:
        pasang_eboot(hasil, eboot)


if __name__ == "__main__":
    main()
