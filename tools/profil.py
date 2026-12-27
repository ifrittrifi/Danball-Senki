#!/usr/bin/env python3
"""Baca profil.txt dengan simbol.txt (nm -n) dari build yang sama.

    python3 -I tools/profil.py profil.txt simbol.txt [berat|semua]
"""
import bisect
import sys
from collections import Counter

prof, syms = sys.argv[1], sys.argv[2]
col = 1 if len(sys.argv) > 3 and sys.argv[3] == "semua" else 2

table = []
for line in open(syms, errors="replace"):
    p = line.split()
    if len(p) == 3 and p[1] in "tTwW" and not p[2].startswith("$"):
        table.append((int(p[0], 16), p[2]))
table.sort()
addr = [a for a, _ in table]
base = next(a for a, n in table if n == "prof_start")

total = Counter()
callers = Counter()                       # baris "lr": asal panggilan sistem
for line in open(prof):
    if line.startswith("#"):
        print(line.rstrip())
        continue
    p = line.split()
    out = total
    if p[0] == "lr":
        p, out = p[1:], callers
    pc = base + int(p[0], 16)
    i = bisect.bisect_right(addr, pc) - 1
    out[table[i][1] if i >= 0 else "?"] += int(p[col])

n = sum(total.values())
if not n:
    sys.exit("tidak ada contoh di kolom ini")
acc = 0
for name, c in total.most_common(60):
    acc += c
    print(f"{100 * c / n:5.1f}% {100 * acc / n:5.1f}%  {name}")
if callers:
    print("\npemanggil panggilan sistem (persen dari semua contoh):")
    for name, c in callers.most_common(20):
        print(f"{100 * c / n:5.1f}%  {name}")
