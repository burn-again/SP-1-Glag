# the living part with everything thrown at it at random, under the sanitizers
from living import *
import random,sys
subprocess.run("gcc -g -O1 -w -fno-builtin -fsanitize=address,undefined -fno-sanitize-recover=undefined -I.. -o mkl mk.c ../lab.c",shell=True,check=True)
CN=[10,15,21,6,6,9,21,9,8]; R=random.Random(int(sys.argv[1]) if len(sys.argv)>1 else 1); J=[]
def job(a):
    rig,sets=a; x=ren(rig,3.0,3,sets,exe='./mkl'); return a,(len(x)<70000 or not np.isfinite(x).all()),float(np.abs(x).max()) if len(x) else 9,float(np.abs(np.diff(x[:,0])).max()) if len(x) else 9
e=lambda: R.choice([0,1,R.random(),R.random()])
for i in list(range(76,89))+list(range(96,104)):
    for f,r in (((0,0,0,0),-3),((1,1,1,1),3),((0,1,0,1),-1),((1,0,1,0),1)): J.append((i,[(121+k,f[k]) for k in range(4)]+[(125,r)]))
for _ in range(300):
    s=[(LIFE+k,e()) for k in range(3)]
    for k in range(4): s+=lfo(k,R.randrange(12),e(),e(),R.randrange(13),e())
    for b in range(5):
        if R.random()<.6: s+=liv(b,R.randrange(10),R.randrange(8),e(),e(),e(),e(),e(),R.randrange(2),[(R.randrange(13),R.randrange(6),2*e()-1) for _ in range(4)])
    if R.random()<.4: s+=[(q,R.randrange(CN[q])) for q in range(9)]+[(112,R.choice([30,60,102,200])),(113,R.randrange(36,61)),(114,R.randrange(10)),(115,R.randrange(11))]
    J.append((R.randrange(104),s))
bad=0;pk=0;n=0
for a,b,p,d in Pool(4).imap_unordered(job,J):
    pk=max(pk,p); n+=p>.99
    if p>.99: print('LOUD',a[0],p,[(i,round(v,2)) for i,v in a[1]])
    if b: bad+=1; print('BAD',a)
print(len(J),'runs, bad',bad,'highest peak %.2f, over .99: %d'%(pk,n))
