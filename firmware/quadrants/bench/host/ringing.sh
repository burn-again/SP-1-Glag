# what rings and what it costs, for the README: the mixes place by place, then voices, kits and bubbles alone. Two minutes (unicorn 2.1.1 and capstone)
CC="arm-none-eabi-gcc -std=gnu99 -O2 -w -I.. -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -T link.ld"
for k in 0 1 2 3; do ( $CC -DFROM=$k -DSTEP=4 -o mixes_$k.elf dev_mixes.c -lgcc && ${PY:-python3} dev_rows.py mixes_$k.elf mixes_$k.json ) & done; wait
for k in 0 1 2 3; do ( $CC -DFROM=$k -o ring_$k.elf ringing.c -lgcc && ${PY:-python3} dev_rows.py ring_$k.elf ring_$k.json ) & done; wait
gcc -O2 -w -I.. -fno-builtin -DTALLY -DHOST -o ring ringing.c && ./ring > ring.txt
python3 - <<'P'
import json, collections, numpy as np
R = collections.defaultdict(list); o = {}
for k in range(4):
    for c, t, u in json.load(open('mixes_%d.json' % k))['rows']: R[t >> 4].append(c)
for t, v in R.items(): o.setdefault(str(t // 100), {})[str(t % 100)] = round(float(np.mean(v)) / 1280, 2)
json.dump(o, open('mixes.json', 'w'))
P
python3 ringing.py
