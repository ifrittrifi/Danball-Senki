#!/bin/sh
# Build lokal: tools/build_host.sh <EBOOT.elf yang sudah didekripsi>
# Semua hasil masuk ke out/ (diabaikan git; jangan pernah di-commit).
set -eu
[ $# -eq 1 ] || { echo "pakai: $0 <EBOOT.elf>" >&2; exit 2; }
ELF=$(realpath "$1")
cd "$(dirname "$0")/.."
P=third_party/psprecomp
cmake -S $P -B out/psprecomp -DCMAKE_C_STANDARD_LIBRARIES=-lm
cmake --build out/psprecomp -j"$(nproc)"
mkdir -p out/gen out/obj
out/psprecomp/tools/allegrexrecomp/allegrexrecomp emit "$ELF" out/gen dsw
python3 tools/split.py out/gen out/split
CF="-O0 -g0 -w -foptimize-sibling-calls -fno-strict-aliasing -fwrapv -I$P/include -Iout/split"
for f in out/split/*.c out/gen/dsw_imports.c; do
    echo "gcc $CF -c $f -o out/obj/$(basename "$f" .c).o"
done | xargs -P"$(nproc)" -I{} sh -c '{}'
gcc -O1 -I$P/include -c host/host.c -o out/host.o
gcc out/host.o out/obj/*.o out/psprecomp/libpsprecomp.a -lm -lpthread -o out/dswhost
echo "jadi: out/dswhost"
