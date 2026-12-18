#!/bin/sh
# SPDX-License-Identifier: MIT
# dev_run.sh OUTDIR [JOBS]: the whole device build's cycle count, per harbor at x1 and five
# more scenarios, each cross-compiled for the M4F (-O2, LTO) and run under dev_cpu.py; then
# dev_group.py sums the cycles by piece. About 4 CPU-minutes a scenario (10 s warm, 5 s counted).
set -e
OUT=$1; J=${2:-4}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$OUT"
one() {
	arm-none-eabi-gcc -std=c99 -O2 -g -flto -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
		-fno-math-errno -ffreestanding -nostdlib -I"$HERE/../.." -I"$HERE/../../web" -I"$HERE/../../glag" \
		-DGL_DEMO_PIECES -DGL_NO_HAZE_RAM -DGL_NO_REVERSE_RAM -DGL_NO_XP_RAM -DLL_LEAN -DLL_DEVICE -DGL_LEAN_ALWAYS -DGL_FM_CAP=12 \
		${XDEFS} -DSCN_H=$1 -DSCN_TS=${2}f -DWARM=${WARM:-1000} -DMEAS=${MEAS:-500} -T "$HERE/link.ld" -o "$OUT/$3.elf" \
		"$HERE/dev_harness.c" "$HERE/../../living_lfo.c" "$HERE/../../web/ll_synth.c" "$HERE/../../web/ll_glag.c" \
		"$HERE/../../glag/glag_engine.c" -lgcc 2>"$OUT/$3.err"
	python3 "$HERE/dev_cpu.py" "$OUT/$3.elf" "$OUT/$3.json"
}
if [ "$#" -ge 5 ]; then one "$3" "$4" "$5"; exit; fi
(for h in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do echo "$h 1.0 h$h"; done
 echo "1 8.0 x1f"; echo "5 8.0 x5f"; echo "7 8.0 x7f"; echo "14 0.125 x14s"; echo "15 8.0 x15f") |
	xargs -P"$J" -L1 sh "$0" "$OUT" 1
python3 "$HERE/dev_group.py" "$OUT"
