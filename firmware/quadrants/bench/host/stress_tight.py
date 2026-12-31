# the fifteen parts of tight.h at the ends of their faders, and in harbors thrown together at random, with and without the arpeggiator of arp.h, under the sanitizers
from lib import *
import random,sys
subprocess.run("gcc -g -O1 -w -fno-builtin -DLAB_RAIN -DLAB_TIGHT -fsanitize=address,undefined -fno-sanitize-recover=undefined -I.. -o mkt mk.c ../lab.c",shell=True,check=True)
CN=[12,18,23,7,10,11,23,10,9]
NEW=[(0,10),(0,11),(1,15),(1,16),(1,17),(2,21),(2,22),(6,21),(6,22),(3,6),(4,7),(4,8),(4,9),(5,9),(5,10),(7,9),(8,8)]
def job(a):
    rig,sets=a; x=ren(rig,3.0,3,sets,exe='./mkt'); return a,(len(x)<70000 or not np.isfinite(x).all()),float(np.abs(x).max()) if len(x) else 9
def room(s): return [(ID['MOD']+s[0],s[1]),(ID['ELEV'],.6),(ID['RLEV'],.6)]
J=[(75,room(s)+[(ID['PAR']+s[0]*4+k,f[k]) for k in range(4)]+[(ID['DEAL']+s[0],r)]) for s in NEW for f,r in (((0,0,0,0),-3),((1,1,1,1),3),((0,1,0,1),-1),((1,0,1,0),1))]
Q=343   # arp.h: scale, octave, tuning, cents, on, order, range, down, leap, rate, through, over, length, gap, pattern
def arp(R,on=None): return [(Q,R.randrange(-1,18)),(Q+1,R.randrange(-2,3)),(Q+2,R.randrange(9)),(Q+3,R.choice([-120,0,120])),(Q+4,R.randrange(3) if on is None else on),(Q+5,R.randrange(6)),(Q+6,R.randrange(1,5)),(Q+7,R.randrange(2)),(Q+8,R.randrange(2)),(Q+9,R.randrange(8)),(Q+10,R.randrange(4)),(Q+11,R.choice([0,1,5,7,12,16])),(Q+12,R.choice([0,1,R.random()])),(Q+13,R.choice([0,1,R.random()])),(Q+14,R.randrange(8))]
R=random.Random(7)
J+=[(75,room(s)+([] if s[0] in (2,4) else [(ID['MOD']+2,22)])+arp(R,2 if s[0]==4 else 1)) for s in NEW for _ in range(5)]
R=random.Random(int(sys.argv[1]) if len(sys.argv)>1 else 1)
for _ in range(160):
    s=[(ID['MOD']+q,R.randrange(CN[q])) for q in R.sample(range(9),9)]; n=R.sample(NEW,4); s+=[(ID['MOD']+q,m) for q,m in n]
    s+=[(ID['DEAL']+q,R.randrange(-3,4)) for q in range(9)]+[(ID['PAR']+q,R.choice([0,1,R.random()])) for q in range(36)]
    s+=[(ID['BPM'],R.choice([30,60,102,200])),(ID['ROOT'],R.randrange(36,61)),(ID['SCALE'],R.randrange(10)),(ID['CHORDS'],R.randrange(11)),(ID['OCT'],R.randrange(-2,3)),(ID['ELEV'],R.random()),(ID['RLEV'],R.random())]
    J.append((R.randrange(76),s+arp(R)))
bad=0; pk=0
for a,b,p in Pool(4).imap_unordered(job,J):
    pk=max(pk,p)
    if b: bad+=1; print('BAD',a[0],a[1][:14])
print(len(J),'runs, bad',bad,'highest peak %.2f'%pk)
