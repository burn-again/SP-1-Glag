#!/bin/sh
# SPDX-License-Identifier: MIT
# Side C's tuner: two engines as WebAssembly inside one page. v23 in full, hooked (hook.py: nothing changed while nothing is
# given away), and Quadrants' Glag with its light pads and kits for the parts that are.
# usage: sh firmware/living_lfo/tuner/build_c.sh   ->  build/side-c.html.  Needs clang with the wasm32 target, wasm-ld, python3.
set -e
cd "$(dirname "$0")"
mkdir -p build/w && rm -f build/w/*.o
python3 hook.py ../web/ll_synth.c ll_synth_c.c
C="clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -w -I../web/include"
L="$C -I. -I.. -I../web -I../glag -DGL_DEMO_PIECES"
$L -c -o build/w/l1.o lt_page.c & $L -c -o build/w/l2.o ll_synth_c.c & $L -c -o build/w/l3.o ../web/ll_glag.c &
$L -c -o build/w/l4.o ../living_lfo.c & $L -c -o build/w/l5.o lt_glag.c & $L -DGL_HOST_TUNE -c -o build/w/l6.o lt_gspace.c & wait
Q="$C -DQD_TUNE -DGL_HOST_TUNE -DQD_TWICE -ffunction-sections -fdata-sections"
$Q -c -o build/w/q1.o lq_glag.c & $Q -c -o build/w/q2.o lq.c & $Q -c -o build/w/q6.o lq_mem.c &
for f in airs drums kits; do $Q -c -o build/w/q_$f.o ../../quadrants/$f.c & done; wait
F="-Wl,--no-entry -Wl,--strip-all -Wl,--gc-sections"
ex() { python3 - "$1" "$2" <<'P'
import re, sys
print(" ".join("-Wl,--export=" + n for n in sorted(set(re.findall(r"EXPORT [a-z0-9_ ]+ \*?(" + sys.argv[2] + r"\w+)\(", "\n".join(open(f).read() for f in sys.argv[1].split()))))))
P
}
$C $F $(ex "lt_page.c ../web/ll_wasm.c" "l[cw]_") -o build/l.wasm build/w/l?.o
$C $F $(ex "lq.c" "lq_") -o build/q.wasm build/w/q*.o
[ "$1" = wasm ] || python3 page.py
ls -la build/l.wasm build/q.wasm
