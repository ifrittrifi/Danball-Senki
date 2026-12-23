"""Pembaca teks Danball Senki W: chunk -DMR (sesudah dibuka dari SLZ) -> daftar pesan.

File teks ada di DA2File_psp_ins.cpk (MRON3.00); huruf utama di DA2File_psp.cpk
berkas 1000. Nomor > 297 = kanji di atlas milik file itu (ditulis sebagai \u25c7n).
Teks hasil ekstrak adalah data game: jangan masukkan ke repo.
"""
import struct
def rng(a,b,skip=''): return ''.join(chr(c) for c in range(ord(a),ord(b)+1) if chr(c) not in skip)
TAB=(' %&\'()*+,-./0123456789:=?'+rng('A','Z')+'_'+rng('a','z')+'±—”…ⅠⅡⅢⅣⅤ♪\u3000、。「」『』'+rng('Ａ','Ｚ')+
     rng('ぁ','ん','ゐゑ')+rng('ァ','ヶ','ヰヱ')+'・ー/()<>?[]~')
assert len(TAB)==297,len(TAB)
def msgs(v):
    tbl,txt,end=struct.unpack_from('<3I',v,0x30+0)[0:3] if False else struct.unpack_from('<3I',v,0x30)
    n=struct.unpack_from('<I',v,0x54+4)[0]
    e=[struct.unpack_from('<II',v,16+tbl+16*k) for k in range((txt-tbl)//16)]
    e=[(i,o) for i,o in e if i]
    out=[]
    for k,(i,o) in enumerate(e):
        nxt=min([x for _,x in e if x>o],default=end-txt)
        out.append((i,v[16+txt+o:16+txt+nxt]))
    return out
HIRA=rng('ぁ','ん','ゎゐゑ')
def dec(b):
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
            s+=TAB[g-1] if 1<=g<=297 else '◇%d'%g
        else:
            i+=1
            if furi is not None:
                if c: furi+=HIRA[c-1] if c<=len(HIRA) else '?'
            elif c==0: s+='$'
            else: s+='<x%02x>'%c
    return s
