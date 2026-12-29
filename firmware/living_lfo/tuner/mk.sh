#!/bin/sh
# native objects of the tuner's v23 (for the checks): sh mk.sh
cd "$(dirname "$0")"; mkdir -p build
F="-std=c99 -O2 -ffp-contract=off -fno-tree-loop-distribute-patterns -Wall -Wextra -I. -I.. -I../web -I../glag -DGL_DEMO_PIECES"
python3 hook.py ../web/ll_synth.c ll_synth_c.c || exit 1
cc $F -w -c lt_glag.c -o build/lt_glag.o & cc $F -c lt_page.c -o build/lt_page.o & cc $F -c ll_synth_c.c -o build/lt_synth.o &
cc $F -c ../web/ll_glag.c -o build/ll_glag.o & cc $F -c ../living_lfo.c -o build/ll.o & cc $F -w -DGL_HOST_TUNE -c lt_gspace.c -o build/lt_gspace.o & wait
