# what the drums drive, set at random and changed while it plays, under the sanitizers
from drive import *
import random
subprocess.run("gcc -g -O1 -w -fno-builtin -fsanitize=address,undefined -fno-sanitize-recover=undefined -I.. -o mkl mk.c ../lab.c",shell=True,check=True)
CN=[10,15,21,6,6,9,21,9,8]; R=random.Random(int(sys.argv[1]) if len(sys.argv)>1 else 1); J=[]
def job(a):
    rig,sets=a; x=ren(rig,4.0,3,sets,exe='./mkl'); return a,(len(x)<90000 or not np.isfinite(x).all()),float(np.abs(x).max()) if len(x) else 9
HI=[15,6,15,3,3,58,1,3,4,58,1,3,4,1,4,9,5,2,3,2,1,1]
for _ in range(330):
    s=[]
    if R.random()<.35: s+=[(q,R.randrange(CN[q])) for q in range(9)]+[(112,R.choice([30,60,102,200])),(113,R.randrange(36,61)),(114,R.randrange(10)),(115,R.randrange(11))]
    s+=[(DR,R.choice([0,1,1.5]))]
    for l in range(4):
        for k in range(NW): s.append((DR+1+l*NW+k, R.uniform(-1,1) if k in(6,10) else R.choice([.02,.3,4]) if k in(8,12) else R.random() if k in(20,21) else R.randrange(-2,3) if k==19 else R.randrange(1 if k==18 else 0,HI[k]+1)))
    s+=[(125,R.randrange(-3,4))]+[(121+k,R.choice([0,.4,1])) for k in range(4)]
    J.append((R.randrange(104),s))
bad=0;pk=0;n=0
for a,b,p in Pool(3).imap_unordered(job,J):
    pk=max(pk,p); n+=p>.99
    if p>.99: print('LOUD',a[0],p)
    if b: bad+=1; print('BAD',a)
print(len(J),'runs, bad',bad,'highest peak %.2f, over .99: %d'%(pk,n))
