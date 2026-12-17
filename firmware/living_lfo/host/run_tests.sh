#!/bin/sh
# Living LFO, Phase 0, on a computer: build the engine with Glag's warnings plus float-only,
# run the brief's checklist, show a minute of open water, and (when the ARM compiler and the
# Python unicorn module are there) count the engine's cycles on a Cortex-M4F.
# usage: sh firmware/living_lfo/host/run_tests.sh [OUTDIR]
set -e
cd "$(dirname "$0")"
OUT=${1:-build}
mkdir -p "$OUT"
CC=${CC:-cc}
# the engine: float only, as on the device (no double anywhere in it)
$CC -std=c99 -O2 -Wall -Wextra -Wpedantic -Wdouble-promotion -Werror -I.. -c ../living_lfo.c -o "$OUT/living_lfo.o"
$CC -std=c99 -O2 -Wall -Wextra -I.. -o "$OUT/ll_test" ll_test.c "$OUT/living_lfo.o" -lm
$CC -std=c99 -O2 -Wall -Wextra -I.. -o "$OUT/ll_sim" ll_sim.c "$OUT/living_lfo.o" -lm
"$OUT/ll_test"
echo
echo "a minute of open water (ll_sim -t 60 -p 20), the last lines:"
"$OUT/ll_sim" -t 60 -p 20 | tail -6

ARM=${ARM:-arm-none-eabi-}
if command -v "${ARM}gcc" > /dev/null 2>&1 && python3 -c 'import unicorn, capstone' 2> /dev/null; then
	echo
	"${ARM}gcc" -std=c99 -O2 -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno \
		-ffreestanding -nostdlib -Wall -Wextra -Wdouble-promotion -Werror -I.. -T cpu/link.ld \
		-o "$OUT/ll_harness.elf" cpu/ll_harness.c ../living_lfo.c -lgcc
	"${ARM}size" "$OUT/ll_harness.elf"
	python3 cpu/ll_cpu.py "$OUT/ll_harness.elf" "$ARM"
	# v12b: the page's Glag voices (web/ll_gv.h) on the same model, beside Glag's own figures
	echo
	sh cpu/gv_prelude.sh ../web/ll_synth.c > "$OUT/gv_prelude.h"
	"${ARM}gcc" -std=c99 -O2 -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno \
		-ffreestanding -nostdlib -Wall -Wextra -Wdouble-promotion -Werror -Wno-unused-function \
		-Wno-unused-const-variable -Wno-unused-variable -I"$OUT" -I../web -I.. -T cpu/link.ld \
		-o "$OUT/gv_harness.elf" cpu/gv_harness.c ../living_lfo.c -lgcc
	python3 cpu/gv_cpu.py "$OUT/gv_harness.elf" "$ARM"
else
	echo
	echo "(no ${ARM}gcc or no unicorn/capstone: Cortex-M4F cycle count skipped)"
fi
