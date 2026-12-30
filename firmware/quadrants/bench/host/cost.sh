# the cycle count, five runs side by side, about a minute; then: python3 cost.py (needs unicorn and capstone)
CC="arm-none-eabi-gcc -std=gnu99 -O2 -w -I.. -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -T link.ld"
for k in 0 1 2 3; do ( $CC -DFROM=$k -DSTEP=4 -o dv_$k.elf dev.c -lgcc && ${PY:-python3} dev_rows.py dv_$k.elf dv_$k.json ) & done
( $CC -o dv_rest.elf dev_rest.c -lgcc && ${PY:-python3} dev_rows.py dv_rest.elf dv_rest.json ) & wait
