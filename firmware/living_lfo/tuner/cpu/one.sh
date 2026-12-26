#!/bin/sh
# one.sh NAME H TS WARM MEAS OUTMASK [SLIMMASK CHORUS ECHO ROOM TAPE DRIVE GLUE]: a harbor of v23's on the cycle model
cd "$(dirname "$0")/.."
B=build/cpu_$1; mkdir -p $B
C="arm-none-eabi-gcc -std=c99 -O2 -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffreestanding -w -I. -I.. -I../web -I../glag -DGL_DEMO_PIECES"
# (the parts that are the same each time are made once)
if [ ! -f build/cpu_p/done ]; then
	mkdir -p build/cpu_p
	python3 cpu/mark.py ll_synth_c.c build/cpu_p/synth.c || exit 1
	$C -fno-tree-loop-distribute-patterns -c cpu/mem.c -o build/cpu_p/mem.o
	$C -flto -Dmemset=pg_set -Dmemcpy=pg_cpy -Dmemmove=pg_mov -Dmemcmp=pg_cmp -c lt_page.c -o build/cpu_p/page.o &
	$C -Ibuild/cpu_p -DLT_WEIGH -flto -c build/cpu_p/synth.c -o build/cpu_p/synth.o & $C -flto -c lt_glag.c -o build/cpu_p/glag.o & $C -flto -c lt_gspace.c -o build/cpu_p/gspace.o &
	$C -flto -c ../web/ll_glag.c -o build/cpu_p/llg.o & $C -flto -c ../living_lfo.c -o build/cpu_p/ll.o & wait
	touch build/cpu_p/done
fi
$C -flto=2 -nostdlib -DSCN_H=$2 -DSCN_TS=${3}f -DWARM=$4 -DMEAS=$5 -DSCN_OUT=$6 -DSCN_SLIM=${7:-0} -DSCN_FX=${8:-0},${9:-0},${10:-0},${11:-0},${12:-0},${13:-0} -T cpu/link.ld -o $B/x.elf cpu/harness.c build/cpu_p/*.o -lgcc 2>$B/err || { head -20 $B/err; exit 1; }
../../../../../venv/bin/python cpu/run.py $B/x.elf build/$1.cyc
rm -r $B
