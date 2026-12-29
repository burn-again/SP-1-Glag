#!/bin/sh
# Is the page as the SP-1?  sh t/sp1.sh DIR: all thirteen pieces, after build_c.sh
set -e
cd "$(dirname "$0")/../../../quadrants"
for f in *.c; do case $f in beyond.c | descents.c | tune*.c) ;; *) ${CC:-cc} -std=gnu99 -O2 -fno-math-errno -ffp-contract=off -w -DQD_SIDEC -I. -I../living_lfo/glag -c "$f" -o "$1/$f.o" & ;; esac; done; wait
${CC:-cc} -std=gnu99 -O2 -w -DQD_SIDEC -I. -I../living_lfo/glag ../living_lfo/tuner/t/sp1.c "$1"/*.o -lm -o "$1/sp1"
echo 0000 0010 0011 0100 0101 0110 0111 1000 1001 1010 1011 1100 1111 | tr ' ' '\n' | xargs -P4 -I{} node ../living_lfo/tuner/t/sp1.js "$1/sp1" {} | sort
