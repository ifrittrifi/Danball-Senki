#!/usr/bin/env python3
"""Terjemahkan overlay (.rif) menjadi C di generated/ovl/.

pakai (dari root repo, sesudah sh tools/build_host.sh):
    python3 tools/overlays.py EBOOT.elf folder_berisi_rif
Dekompresi SLZ memakai fungsi milik game sendiri lewat out/dswhost (DSW_UNSLZ).
"""
import glob
import os
import shutil
import struct
import subprocess
import sys
import tempfile

eboot, rifdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
host = os.path.join(root, "out/dswhost")
recomp = os.path.join(root, "out/psprecomp/tools/allegrexrecomp/allegrexrecomp")
out = os.path.join(root, "generated/ovl")


def fnv(data):
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


env = {k: v for k, v in os.environ.items() if k != "ALLEGREX_SEEDS"}
os.makedirs(out, exist_ok=True)
table = []
with tempfile.TemporaryDirectory() as tmp:
    for rif in sorted(glob.glob(os.path.join(rifdir, "*Overlay.rif"))):
        name = os.path.basename(rif).split("Overlay")[0].lower()
        work = os.path.join(tmp, name + ".rif")
        shutil.copy(rif, work)
        subprocess.run([host, eboot], env=dict(env, DSW_UNSLZ=work), check=True, stderr=subprocess.DEVNULL)
        elf = open(work + ".bin", "rb").read()
        phoff = struct.unpack_from("<I", elf, 28)[0]
        _, off, base, _, size, _ = struct.unpack_from("<6I", elf, phoff)
        img = elf[off:off + size]
        # kode berakhir pada `jr $ra` terakhir (+ delay slot); sisanya data
        code = max(i + 8 for i in range(0, len(img) - 3, 4) if img[i:i + 4] == b"\x08\x00\xe0\x03")
        open(os.path.join(tmp, name + ".img"), "wb").write(img)
        gen = os.path.join(tmp, "gen_" + name)
        os.mkdir(gen)
        prefix = "ovl_" + name
        subprocess.run([recomp, "emit-ovl", os.path.join(tmp, name + ".img"), "%X" % base, "%X" % code,
                        gen, prefix], env=env, check=True)
        for ext in ("_funcs.c", "_funcs.h"):
            shutil.copy(os.path.join(gen, prefix + ext), out)
        table.append((name, base, size, fnv(img[:256]), prefix))

with open(os.path.join(out, "ovl_table.c"), "w") as f:
    f.write("/* dibuat tools/overlays.py */\n#include <psprecomp/overlay.h>\n\n")
    for t in table:
        f.write("void %s_register(void);\n" % t[4])
    f.write("\nconst psp_ovl_desc psp_ovl_table[] = {\n")
    for name, base, size, h, prefix in table:
        f.write('    { "%s", 0x%08Xu, 0x%Xu, 0x%08Xu, %s_register },\n' % (name, base, size, h, prefix))
    f.write("    { 0, 0, 0, 0, 0 }\n};\n")
print("%d overlay -> %s" % (len(table), out))
