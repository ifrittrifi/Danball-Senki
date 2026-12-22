#!/bin/sh
# Build lokal dari kode di generated/. Hasil: out/dswhost
set -eu
cd "$(dirname "$0")/.."
P=third_party/psprecomp
cmake -S $P -B out/psprecomp -DCMAKE_C_STANDARD_LIBRARIES=-lm
cmake --build out/psprecomp -j"$(nproc)"
mkdir -p out/obj
CF="-O1 -g0 -w -foptimize-sibling-calls -fno-var-tracking -fno-strict-aliasing -fwrapv -I$P/include -Igenerated -Igenerated/ovl"
for f in generated/*.c generated/ovl/*.c; do
    [ -f "$f" ] || continue
    echo "gcc $CF -c $f -o out/obj/$(basename "$f" .c).o"
done | xargs -P"${JOBS:-$(nproc)}" -I{} sh -c '{}'
gcc -O1 -I$P/include -Igame -c host/host.c -o out/host.o
gcc -O1 -I$P/include -c game/hooks.c -o out/hooks.o
gcc -O2 -c game/rpool.c -o out/rpool.o
gcc out/host.o out/hooks.o out/rpool.o out/obj/*.o out/psprecomp/libpsprecomp.a -lm -lpthread -o out/dswhost
echo "jadi: out/dswhost"
