# the fifteen parts of tight.h at the ends of their faders, and in harbors thrown together at random, under the sanitizers
from lib import *
import random,sys
subprocess.run("gcc -g -O1 -w -fno-builtin -DLAB_RAIN -DLAB_TIGHT -fsanitize=address,undefined -fno-sanitize-recover=undefined -I.. -o mkt mk.c ../lab.c",shell=True,check=True)
CN=[12,18,23,7,10,11,23,10,9]
NEW=[(0,10),(0,11),(1,15),(1,16),(1,17),(2,21),(2,22),(6,21),(6,22),(3,6),(4,7),(4,8),(4,9),(5,9),(5,10),(7,9),(8,8)]
def job(a):
    rig,sets=a; x=ren(rig,3.0,3,sets,exe='./mkt'); return a,(len(x)<70000 or not np.isfinite(x).all()),float(np.abs(x).max()) if len(x) else 9
def room(s): return [(ID['MOD']+s[0],s[1]),(ID['ELEV'],.6),(ID['RLEV'],.6)]
J=[(75,room(s)+[(ID['PAR']+s[0]*4+k,f[k]) for k in range(4)]+[(ID['DEAL']+s[0],r)]) for s in NEW for f,r in (((0,0,0,0),-3),((1,1,1,1),3),((0,1,0,1),-1),((1,0,1,0),1))]
R=random.Random(int(sys.argv[1]) if len(sys.argv)>1 else 1)
for _ in range(160):
    s=[(ID['MOD']+q,R.randrange(CN[q])) for q in R.sample(range(9),9)]; n=R.sample(NEW,4); s+=[(ID['MOD']+q,m) for q,m in n]
    s+=[(ID['DEAL']+q,R.randrange(-3,4)) for q in range(9)]+[(ID['PAR']+q,R.choice([0,1,R.random()])) for q in range(36)]
    s+=[(ID['BPM'],R.choice([30,60,102,200])),(ID['ROOT'],R.randrange(36,61)),(ID['SCALE'],R.randrange(10)),(ID['CHORDS'],R.randrange(11)),(ID['OCT'],R.randrange(-2,3)),(ID['ELEV'],R.random()),(ID['RLEV'],R.random())]
    J.append((R.randrange(76),s))
bad=0; pk=0
for a,b,p in Pool(4).imap_unordered(job,J):
    pk=max(pk,p)
    if b: bad+=1; print('BAD',a[0],a[1][:14])
print(len(J),'runs, bad',bad,'highest peak %.2f'%pk)
