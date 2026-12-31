#!/bin/sh
# SPDX-License-Identifier: MIT
# The composer's three engines as one WebAssembly file -> build/cx.wasm. Needs clang with the wasm32 target, wasm-ld and python3.
set -e
cd "$(dirname "$0")"; mkdir -p build
T=../../living_lfo/tuner
C="clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -w -I../../living_lfo/web/include -DQD_TUNE -DGL_HOST_TUNE -ffunction-sections -fdata-sections"
$C -c -o build/a.o compose.c & $C -c -o build/b.o cx_tex.c & $C -c -o build/c.o $T/lq_glag.c & $C -c -o build/d.o $T/lq.c & wait
$C -c -o build/e.o $T/lq_mem.c & for f in airs drums kits; do $C -c -o build/q_$f.o ../$f.c & done; wait
clang --target=wasm32 -nostdlib -Wl,--no-entry -Wl,--strip-all -Wl,--gc-sections $(sed -n 's/^EXPORT [a-z ]*\*\{0,1\}\(cx_[a-z_]*\)(.*/-Wl,--export=\1/p' compose.c) -o build/cx.wasm build/*.o
ls -la build/cx.wasm
