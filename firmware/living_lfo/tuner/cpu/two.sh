#!/bin/sh
# one.sh NAME H TS WARM MEAS OUTMASK: a harbor of v23's on the cycle model
cd "$(dirname "$0")/.."
B=build/cpu_$1; mkdir -p $B
C="arm-none-eabi-gcc -std=c99 -O2 -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffreestanding -w -I. -I.. -I../web -I../glag -DGL_DEMO_PIECES"
# (the parts that are the same each time are made once)
if [ ! -f build/cpu_o2/done ]; then
	mkdir -p build/cpu_o2
	python3 cpu/mark.py ll_synth_c.c build/cpu_o2/synth.c || exit 1
	$C -fno-tree-loop-distribute-patterns -c cpu/mem.c -o build/cpu_o2/mem.o
	$C -flto -Dmemset=pg_set -Dmemcpy=pg_cpy -Dmemmove=pg_mov -Dmemcmp=pg_cmp -c lt_page.c -o build/cpu_o2/page.o &
	$C -flto -c build/cpu_o2/synth.c -o build/cpu_o2/synth.o & $C -flto -c lt_glag.c -o build/cpu_o2/glag.o &
	$C -flto -c ../web/ll_glag.c -o build/cpu_o2/llg.o & $C -flto -c ../living_lfo.c -o build/cpu_o2/ll.o & wait
	touch build/cpu_o2/done
fi
$C -flto=2 -nostdlib -DSCN_H=$2 -DSCN_TS=${3}f -DWARM=$4 -DMEAS=$5 -DSCN_OUT=$6 -T cpu/link.ld -o $B/x.elf cpu/harness.c build/cpu_o2/*.o -lgcc 2>$B/err || { head -20 $B/err; exit 1; }
../../../../../venv/bin/python cpu/run.py $B/x.elf build/$1.cyc
rm -r $B
