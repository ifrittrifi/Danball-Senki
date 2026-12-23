#!/usr/bin/env python3
"""Pasang terjemahan Inggris ke ISO Danball Senki W (NPJH50618) milikmu.

    python3 terjemah.py "asli.iso" "Danball-Senki.iso"

ISO asli hanya dibaca; hasilnya berkas baru (perlu ruang kosong sebesar ISO).
Cukup Python 3, tanpa pustaka tambahan (bisa di Termux).
"""
import os
import shutil
import struct
import sys

# (berkas di DA2File_psp_ins.cpk, nomor chunk): {id pesan: teks Inggris}
TERJEMAHAN = {
    (13013, 9): {
        20001: "Choose an LBX.",
        20079: "Change parts, weapons and cores.",
        20080: "Choose the LBX player.",
        20081: "Set Attack Functions.",
        20082: "Set battle items.",
    },
    (13011, 6): {20114: "Select a character to open the menu."},
}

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
        p=base+ro+r*rlen; row={}
        for fl,name,const in cols:
            if fl&0x40: row[name],p=val(b,p,fl&15,S,base+do)
            else: row[name]=const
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


def enc(s):
    out=bytearray()
    for i,line in enumerate(s.split('\n')):
        if i: out+=b'\x80\x80'
        for c in line:
            g=TAB.index(c)+1; out+=bytes((0x80|(g&127),g>>7))
    return bytes(out)+b'\0'

def pack(src):
    n=len(src); runs=[1]*n
    for i in range(n-2,-1,-1):
        if src[i]==src[i+1]: runs[i]=runs[i+1]+1
    head={}; best=[(0,0)]*n
    for i in range(n):
        k=src[i:i+3]; bl=bd=0
        if len(k)==3:
            for j in reversed(head.get(k,())):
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


def susun_ulang(raw, baru):
    """Ganti pesan di chunk teks; ukurannya tetap, posisi pesan disusun ulang."""
    raw = bytearray(raw)
    tbl, txt, gly = struct.unpack_from("<3I", raw, 0x30)
    ent = [(16 + tbl + 16 * j,) + struct.unpack_from("<II", raw, 16 + tbl + 16 * j)
           for j in range((txt - tbl) // 16)]
    ent = [e for e in ent if e[1]]
    ada = {e[1] for e in ent}
    hilang = [i for i in baru if i not in ada]
    if hilang:
        sys.exit("pesan tidak ditemukan: %s (ISO berbeda versi?)" % hilang)
    offs = sorted({e[2] for e in ent})
    area = bytes(raw[16 + txt:16 + gly])
    used = len(area.rstrip(b"\0")) + 1
    lama = {o: area[o:(offs[j + 1] if j + 1 < len(offs) else used)] for j, o in enumerate(offs)}
    blob, di = bytearray(), {}
    for at, i, o in ent:
        kunci = (o, i if i in baru else None)
        if kunci not in di:
            di[kunci] = len(blob)
            blob += enc(baru[i]) if i in baru else lama[o]
        struct.pack_into("<I", raw, at + 4, di[kunci])
    if len(blob) > gly - txt:
        sys.exit("teks terlalu panjang: %d > %d byte" % (len(blob), gly - txt))
    raw[16 + txt:16 + gly] = blob + bytes(gly - txt - len(blob))
    return bytes(raw)


def berkas_ins(f):
    """Posisi tiap file DA2File_psp_ins.cpk di dalam ISO: {nomor: (posisi, ukuran)}."""
    def baca(o, n):
        f.seek(o)
        return f.read(n)

    def isi(lba, n):
        b, i = baca(lba * 2048, n), 0
        while i < len(b):
            l = b[i]
            if not l:
                i = (i // 2048 + 1) * 2048
                continue
            r = b[i:i + l]
            yield (r[33:33 + r[32]].decode("latin1").split(";")[0],
                   struct.unpack_from("<I", r, 2)[0], struct.unpack_from("<I", r, 10)[0])
            i += l

    if baca(16 * 2048 + 1, 5) != b"CD001":
        sys.exit("bukan berkas ISO (CSO/CHD harus diubah ke ISO dulu)")
    akar = baca(16 * 2048, 2048)[156:190]
    cur = (struct.unpack_from("<I", akar, 2)[0], struct.unpack_from("<I", akar, 10)[0])
    for nama in ("PSP_GAME", "USRDIR", "DA2File_psp_ins.cpk"):
        cur = next(((a, s) for n, a, s in isi(*cur) if n == nama), None)
        if not cur:
            sys.exit("%s tidak ada di ISO ini" % nama)
    base = cur[0] * 2048
    h = utf(baca(base + 16, 2048))[0]
    t = utf(baca(base + h["ItocOffset"] + 16, h["ItocSize"] - 16))[0]
    rows = sorted((r for k in ("DataL", "DataH") if t.get(k) for r in utf(t[k])),
                  key=lambda r: r["ID"])
    p, out = h["ContentOffset"], {}
    for r in rows:
        out[r["ID"]] = (base + p, r["FileSize"])
        p += (r["FileSize"] + 2047) // 2048 * 2048
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    asal, hasil = sys.argv[1], sys.argv[2]
    if os.path.exists(hasil):
        sys.exit("berkas hasil sudah ada: " + hasil)
    tulis = []
    with open(asal, "rb") as f:
        daftar = berkas_ins(f)
        for (nomor, k), baru in TERJEMAHAN.items():
            o, n = daftar[nomor]
            f.seek(o)
            data = f.read(n)
            semua = chunks(data)
            tag, besar, off = semua[k]
            d = data[off:]
            if tag != b"-DMR" or d[:4] != b"SLZ\x02":
                sys.exit("file %d tidak seperti yang diharapkan (ISO berbeda versi?)" % nomor)
            raw = susun_ulang(buka_slz(d), baru)
            padat = pack(raw)
            slz = bytearray(d[:32]) + struct.pack("<H", len(padat)) + padat
            struct.pack_into("<I", slz, 8, len(padat) + 2)
            ruang = min([v[2] for v in semua if v[2] > off] or [n]) - off
            if len(slz) > ruang or buka_slz(bytes(slz)) != raw:
                sys.exit("file %d: hasil tidak muat (%d > %d)" % (nomor, len(slz), ruang))
            tulis.append((o + off, bytes(slz) + bytes(ruang - len(slz))))
    print("menyalin ISO, tunggu beberapa menit...")
    shutil.copyfile(asal, hasil)
    with open(hasil, "r+b") as f:
        for posisi, isi in tulis:
            f.seek(posisi)
            f.write(isi)
    print("selesai: %d bagian teks diganti -> %s" % (len(tulis), hasil))


if __name__ == "__main__":
    main()
