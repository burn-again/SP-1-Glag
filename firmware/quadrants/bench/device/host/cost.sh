# SPDX-License-Identifier: MIT
# what each setting costs on the cycle model, in % of a 2 ms block; five runs side by side. cost.sh OUT [HOME blocks] [PLACES blocks]; needs unicorn and capstone
H=$(cd "$(dirname "$0")" && pwd); O=${1:-/tmp/bench_cost}; mkdir -p $O; cd $O
CC="arm-none-eabi-gcc -std=gnu99 -O2 -ffast-math -fno-finite-math-only -funroll-loops --param max-unroll-times=4 -w -I$H/../app/src -I$H/../.. -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -DLAB_LIBC -DLAB_NOTAP -DTB=16 -DWS=16 -include $H/../app/src/bp.h ${EXTRA:-}"
for k in 0 1 2 3 4; do ( $CC -fno-builtin -fno-tree-loop-distribute-patterns -c -o mem_$k.o $H/../../../device/app/src/qd_mem.c 2>/dev/null || $CC -fno-builtin -fno-tree-loop-distribute-patterns -c -o mem_$k.o $QD_MEM
$CC -T $H/../../host/link.ld -DFROM=$k -DSTEP=5 -DHOME=${2:-5000} ${3:+-DPLACES=$3} -o c_$k.elf $H/cost.c $H/../app/src/bp.c $H/../../lab.c mem_$k.o -lgcc && ${PY:-python3} $H/cost_rows.py c_$k.elf c_$k.json ) & done; wait
${PY:-python3} $H/cost.py $O
