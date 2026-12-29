#!/bin/sh
# the replacement engine for the checks, as a library: sh mkq.sh
cd "$(dirname "$0")"; mkdir -p build
F="-std=c99 -O2 -fPIC -ffunction-sections -fdata-sections -fno-math-errno -DQD_TUNE -DGL_HOST_TUNE -DQD_TWICE"
cc $F -w -c lq_glag.c -o build/lq_glag.o & cc $F -Wall -Wextra -c lq.c -o build/lq.o &
for f in airs drums kits; do cc $F -w -c ../../quadrants/$f.c -o build/q_$f.o & done; wait
cc -shared -Wl,--gc-sections -Wl,-Bsymbolic -Wl,--no-undefined -Wl,--version-script=lq.map build/lq.o build/lq_glag.o build/q_airs.o build/q_drums.o build/q_kits.o -o build/lq.so -lm
