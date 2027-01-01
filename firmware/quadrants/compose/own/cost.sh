#!/bin/sh
# SPDX-License-Identifier: MIT
# What our own players take, on the cycle model -> build/own.txt. Needs arm-none-eabi-gcc, and python3 with unicorn and capstone ($PY)
set -e
cd "$(dirname "$0")"; mkdir -p ../build
sed -n '/^static float hbus\[4\]/,/^\/\* what the listeners hear/p' ../compose.c | sed '$d' > ../build/mix.h
arm-none-eabi-gcc -std=gnu99 -O2 -w -I../../bench -I../build -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -T ../../bench/host/link.ld -o ../build/own.elf cost.c -lgcc
${PY:-python3} ../../bench/host/dev_rows.py ../build/own.elf ../build/own.json
${PY:-python3} - <<'P'
import json
d=json.load(open('../build/own.json'));r={}
for x in d['rows']: r.setdefault(x[1],[]).append(x[0])
W={1:'acid, saw',2:'acid, hollow',3:'kit, no part',4:'1 thump',5:'2',6:'3',7:'no puff',8:'1 puff',9:'2',10:'3',11:'shove',12:'water',13:'murmur',14:'wheels',15:'mixing a line',16:'and a low cut',17:'mixing a kit',18:'up to 24 kHz',20:'strings 0',21:'1',22:'2',23:'3',24:'register 0',25:'1',26:'2',27:'3',30:'44 byte kit',31:'drops',32:'surf',33:'eight strings',40:'octave',41:'shifted',42:'one-bit echo',43:'shift room',50:'feeds itself',51:'pulses',52:'bent cosine',53:'swarm',54:'folded sine',55:'noise to note',56:'strings that hear',57:'chord through drums'}
for t in sorted(r): a=r[t]; print(f"{W.get(t,t):<16}{sum(a)/len(a)/1280:6.2f}  most {max(a)/1280:6.2f}")
P
