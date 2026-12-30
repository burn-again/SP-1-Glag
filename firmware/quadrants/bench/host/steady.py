"""does it bend, and is it in the scale? voices alone (drums and air muted): peaks tracked from frame to frame"""
import sys, numpy as np
from multiprocessing import Pool
from lib import *
SR=24000
SC=[[0,2,3,5,7,9,10],[0,2,3,5,7,8,10],[0,1,3,5,7,8,10],[0,2,4,6,7,9,11],[0,3,5,7,10],[0,1,5,7,10],[0,2,3,7,8],[0,2,4,5,7,9,11],[0,2,3,5,7,8,11],[0,1,5,7,8],[0,2,4,5,7,8,11]]
def job(a):
    rig,sets=a
    x=ren(rig,30,3,sets); x=np.asarray(x); x=x.mean(1) if x.ndim>1 else x
    n=8192; hop=1024; w=np.blackman(n); F=np.array([np.abs(np.fft.rfft(x[i:i+n]*w)) for i in range(0,len(x)-n,hop)])
    P=[]
    for f in F:
        l=np.log(f+1e-9); k=np.where((l[1:-1]>l[:-2])&(l[1:-1]>=l[2:])&(f[1:-1]>f.max()*.06)&(f[1:-1]>F.max()*.01))[0]+1
        d=.5*(l[k-1]-l[k+1])/(l[k-1]-2*l[k]+l[k+1]); h=(k+d)*SR/n; m=(h>70)&(h<1400); P.append((h[m],f[k][m]))
    num=den=0; C=[]
    for (h0,a0),(h1,a1) in zip(P,P[1:]):
        for h,a_ in zip(h0,a0):
            if not len(h1): continue
            j=np.argmin(np.abs(h1-h)); c=1200*np.log2(h1[j]/h)
            if abs(c)<70: e=min(a_,a1[j]); num+=e*abs(c); den+=e
    g=num/max(den,1e-9)/(hop/SR)
    off=[(abs(((69+12*np.log2(h/440))+.5)%1-.5)*100,a_) for hh,aa in P for h,a_ in zip(hh,aa)]
    o=np.array(off); inn=(o[:,1]*(o[:,0]<20)).sum()/o[:,1].sum() if len(o) else 0
    return rig,g,inn
if __name__=='__main__':
    J=[(r,[(128,1),(129,1)]) for r in list(range(89,104))]
    with Pool(4) as p:
        for r,g,i in p.map(job,J,chunksize=1): print(r,'glide %5.0f cents/s'%g,'on a semitone %3.0f%%'%(100*i))
