# the seven steady voices and their eight mixes, four runs side by side, under a minute (unicorn 2.1.1 and capstone)
CC="arm-none-eabi-gcc -std=gnu99 -O2 -w -I.. -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -T link.ld"
for k in 0 1 2 3; do ( $CC -DFROM=$k -DSTEP=4 -o d6_$k.elf dev_steady.c -lgcc && ${PY:-python3} dev_rows.py d6_$k.elf d6_$k.json ) & done; wait
python3 - <<'P'
import json,collections,numpy as np
R=collections.defaultdict(list)
for k in range(4):
    for c,t,u in json.load(open('d6_%d.json'%k))['rows']: R[t].append(c)
V='piano organ glass pulse nylon under confetti'.split(); o={'snd':{},'rig':{}}
for j in range(7):
    v=[(np.mean(R[j<<4|h])/1280,np.max(R[j<<4|h])/1280) for h in range(3)]; o['snd'][j+14]=(round(v[0][0],2),round(max(x[1] for x in v),1)); print(V[j],o['snd'][j+14],'hot %.1f cold %.1f'%(v[1][0],v[2][0]))
for j in range(8): v=R[(j+20)<<4]; o['rig'][96+j]=(round(np.mean(v)/1280,2),round(np.max(v)/1280,1)); print(96+j,o['rig'][96+j])
json.dump(o,open('cost6.json','w'))
P
