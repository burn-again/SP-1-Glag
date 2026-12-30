# the living part and its mixes, four runs side by side, about a minute (needs unicorn and capstone; use unicorn 2.1.1, as 2.1.4 now and then loses a load)
CC="arm-none-eabi-gcc -std=gnu99 -O2 -w -I.. -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -T link.ld"
for k in 0 1 2 3; do ( $CC -DFROM=$k -DSTEP=4 -o d4_$k.elf dev_living.c -lgcc && ${PY:-python3} dev_rows.py d4_$k.elf d4_$k.json ) & done; wait
python3 - <<'P'
import json,collections,numpy as np
R=collections.defaultdict(list)
for k in range(4):
    for c,t,u in json.load(open('d4_%d.json'%k))['rows']: R[t].append(c)
o={t:(round(np.mean(v)/1280,2),round(np.max(v)/1280,1)) for t,v in R.items()}
F='none lowpass SEM Polivoks resonant notch comb gate mouth chord'.split(); D='- cheby fuzz xor tzfm alias divider slew'.split(); L='off tide slope euclid steps wander rungler storm bounce nerve breath stairs'.split()
for nm,b,n in (('voice filter',0,F),('voice dirt',10,D),('all filter',20,F),('all dirt',30,D),('four lfos',40,L)): print(nm,' '.join('%s %s'%(n[i],'/'.join(map(str,o[(b+i)<<4]))) for i in range(len(n)) if (b+i)<<4 in o))
for j in range(60,73):
    if j<<4 in o: print('rig',j+16,o[j<<4],'buses',o.get(j<<4|1),'whole',o.get(j<<4|2))
json.dump({str(k):v for k,v in o.items()},open('cost4.json','w'))
P
