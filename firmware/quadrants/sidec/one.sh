#!/bin/sh
# one.sh NAME: d/NAME.h on the cycle model -> r/NAME.cyc
cd @HERE@; P=@LEAN@/firmware/living_lfo/tuner; O=@TUNER@/firmware/living_lfo/tuner; B=b/$1; mkdir -p $B r
C="arm-none-eabi-gcc -std=c99 -O2 -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding -ffunction-sections -fdata-sections -w -DQD_TUNE -DGL_HOST_TUNE -I. -I$P -I$P/../.. -I$P/../../quadrants"
if [ "$1" = parts ]; then mkdir -p o; $C -c $P/lq_glag.c -o o/glag.o & for f in airs drums kits; do $C -c $P/../../quadrants/$f.c -o o/$f.o & done; $C -fno-tree-loop-distribute-patterns -c $O/cpu/mem.c -o o/mem.o; wait; exit; fi
$C -nostdlib -Wl,--gc-sections "-DDATA=\"d/$1.h\"" -T $O/cpu/link.ld -o $B/x.elf weigh.c o/*.o -lgcc 2>$B/err || { head -20 $B/err; exit 1; }
arm-none-eabi-size $B/x.elf | tail -1
python3 run2.py $B/x.elf r/$1.cyc
