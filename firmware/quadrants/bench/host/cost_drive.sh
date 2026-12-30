# what the drums that drive cost, two runs side by side, under a minute (needs unicorn 2.1.1 and capstone)
CC="arm-none-eabi-gcc -std=gnu99 -O2 -w -I.. -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -T link.ld"
for k in 0 1; do ( $CC -DFROM=$k -o d10_$k.elf dev_drive.c -lgcc && ${PY:-python3} dev_rows.py d10_$k.elf d10_$k.json ) & done; wait
python3 - <<'P'
import json,collections,numpy as np
R=collections.defaultdict(list)
for k in range(2):
    for c,t,u in json.load(open('d10_%d.json'%k))['rows']: R[t>>4].append(c/1280)
N=['silent lanes, own patterns','duck','eight targets','brightness','throws','counter melody','arp','silent, the rhythm’s hits','off','tune patterns, four levels']
for g in range(2):
    b=np.mean(R[g])
    for c in range(10): v=R[c*10+g]; print(g,'%-28s mean %.2f  over base %+.2f  worst %.1f  moves %.2f lanes %.2f'%(N[c],np.mean(v),np.mean(v)-b,max(v),np.mean(R.get(c*10+g+100,[0])),np.mean(R.get(c*10+g+200,[0]))))
P
