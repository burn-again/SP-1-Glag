# every newer part at the ends of its faders and stops, and everything thrown together at random, under the sanitizers
from lib import *
import random,sys
subprocess.run("gcc -g -O1 -w -fno-builtin -fsanitize=address,undefined -fno-sanitize-recover=undefined -I.. -o mks mk.c ../lab.c",shell=True,check=True)
CN=[10,15,21,6,6,9,21,9,8]
def job(a):
    rig,sets=a; x=ren(rig,3.0,3,sets,exe='./mks'); return a,(len(x)<70000 or not np.isfinite(x).all()),float(np.abs(x).max()) if len(x) else 9
J=[(i,[(ID['FAD']+k,f[k]) for k in range(4)]+[(ID['ROCK'],r)]) for i in range(33,76) for f,r in (((0,0,0,0),-3),((1,1,1,1),3),((0,1,0,1),-1),((1,0,1,0),1))]
R=random.Random(int(sys.argv[1]) if len(sys.argv)>1 else 1)
for _ in range(260):
    s=[(ID['MOD']+q,R.randrange(CN[q])) for q in R.sample(range(9),9)]
    s+=[(ID['DEAL']+q,R.randrange(-3,4)) for q in range(9)]+[(ID['PAR']+q,R.choice([0,1,R.random()])) for q in range(36)]+[(ID['STR']+q,R.choice([0,1,R.random()])) for q in range(36)]
    s+=[(ID['CHR']+b,R.randrange(9)) for b in range(4)]+[(ID['ENV']+q,R.choice([.002,.05,1,9])) for q in range(10)]+[(ID['DRUM']+q,R.randrange(40)) for q in range(4)]+[(ID['TIME']+q,R.random()) for q in range(4)]
    s+=[(ID['BPM'],R.choice([30,60,102,200])),(ID['ROOT'],R.randrange(36,61)),(ID['SCALE'],R.randrange(10)),(ID['CHORDS'],R.randrange(11)),(ID['ANSK'],R.randrange(5)),(ID['OCT'],R.randrange(-2,3)),(ID['OCT']+1,R.randrange(-2,3)),(ID['ELEV'],R.random()),(ID['RLEV'],R.random())]
    J.append((R.randrange(76),s))
bad=0; pk=0
for a,b,p in Pool(4).imap_unordered(job,J): 
    pk=max(pk,p)
    if b: bad+=1; print('BAD',a)
print(len(J),'runs, bad',bad,'highest peak %.2f'%pk)
