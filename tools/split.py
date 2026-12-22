#!/usr/bin/env python3
"""PES6-NX: build/gen/dsw_funcs.c (one 53 MB translation unit) -> build/gen_nx/dsw_funcs_partNN.c.

The Android and desktop hosts compile the EBOOT's C as one file with clang. GCC (devkitA64) on one
53 MB unit needs more memory than the build container has and uses one core; cut at function
boundaries into ~6 MB parts instead, the way tools/ovl_recomp.py cuts the overlays. The names stay
psp_func_/psp_at_ (already external); bodies are static and travel with their thunks; the
registration table goes in the last part, so every psp_at_ gets a declaration in the header.

usage: split_eboot.py [gen_dir] [out_dir]
"""
import glob
import os
import re
import sys

CHUNK_BYTES = 6 * 1024 * 1024
FUNC_MARK = "\n/* ---------------------------------------------------------------\n * psp_func_"
REG_MARK = "\n/* ---------------------------------------------------------------\n * Populate the dispatch table"


def main():
    gen = sys.argv[1] if len(sys.argv) > 1 else "build/gen"
    out = sys.argv[2] if len(sys.argv) > 2 else "build/gen_nx"
    os.makedirs(out, exist_ok=True)
    src = open(os.path.join(gen, "dsw_funcs.c")).read()
    hdr = open(os.path.join(gen, "dsw_funcs.h")).read()

    ats = re.findall(r"^void (psp_at_[0-9A-F]{8})\(void\)", src, flags=re.M)
    decls = "".join("void %s(void);\n" % a for a in ats)
    tail = "\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n"
    if hdr.endswith(tail):
        hdr = hdr[:-len(tail)] + "\n" + decls + tail
    else:
        hdr += "\n" + decls
    open(os.path.join(out, "dsw_funcs.h"), "w").write(hdr)

    reg_at = src.rindex(REG_MARK)
    body, registration = src[:reg_at], src[reg_at:]
    pieces = body.split(FUNC_MARK)
    preamble, funcs = pieces[0], [FUNC_MARK + f for f in pieces[1:]]
    for old in glob.glob(os.path.join(out, "dsw_funcs_part*.c")):
        os.remove(old)
    parts, cur, size = [], [], 0
    for f in funcs:
        cur.append(f)
        size += len(f)
        if size >= CHUNK_BYTES:
            parts.append(cur)
            cur, size = [], 0
    parts.append(cur)
    for i, part in enumerate(parts):
        with open(os.path.join(out, "dsw_funcs_part%02d.c" % i), "w") as f:
            f.write(preamble)
            f.write("".join(part))
            if i == len(parts) - 1:
                f.write(registration)
    print("%d functions, %d psp_at_, %d parts -> %s" % (len(funcs), len(ats), len(parts), out))


if __name__ == "__main__":
    main()
