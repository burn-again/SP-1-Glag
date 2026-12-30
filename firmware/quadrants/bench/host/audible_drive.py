# every target, moved by a silent lane: how different is it from the same without (dB, relative to the sound; above -30 one can hear it)
from drive import *
import json
CN=[10,15,21,6,6,9,21,9,8]
def job(a):
    name,rig,sets,dest,amt=a; base=w(0,SRC=1,RATE=0,SEND=1)
    x=ren(rig,9,7,list(sets)+base); y=ren(rig,9,7,list(sets)+base+w(0,T1=dest,A1=amt,S1=0,D1=.5)); return name,dest,amt,rel(x,y),float(np.abs(y).max()),float(np.abs(np.diff(y,axis=0)).max()/max(1e-9,np.abs(np.diff(x,axis=0)).max()))
J=[]
for d in range(1,14):
    for amt in ((.9,) if d in(10,11,13) else (-.9,.9)): J.append(('mix96',96,(),d,amt))
    for amt in ((.9,) if d in(10,11,13) else (-.9,.9)): J.append(('mix70',70,(),d,amt))
for v in range(1,21): J+=[('voice %d'%v,96,((2,v),)+(((6,0),) if v==0 else ()),14+k,s) for k in range(4) for s in (-.8,.8)]
for v in (2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20): J+=[('answer %d'%v,96,((2,10 if v!=10 else 14),(6,v),(116,1)),18+k,s) for k in range(4) for s in (-.8,.8)]
for v in range(2,6): J+=[('hits %d'%v,96,((3,v),),22+k,s) for k in range(4) for s in (-.8,.8)]
for v in range(1,6): J+=[('air %d'%v,96,((4,v),),26+k,s) for k in range(4) for s in (-.8,.8)]
for v in range(1,9): J+=[('fx %d'%v,96,((5,v),),30+k,s) for k in range(4) for s in (-.8,.8)]
for v in range(1,9): J+=[('echo %d'%v,96,((7,v),),12,s) for s in (-.8,.8)]
if __name__=='__main__':
    R=Pool(4).map(job,J); o={}
    for n,d,a,r,p,c in R: o.setdefault((n,d),[]).append((a,r,p,c))
    for (n,d),L in o.items():
        b=max(x[1] for x in L); print(('  ' if b>-30 else '??')+' %-10s %2d '%(n,d)+'  '.join('%+.1f: %.0f dB%s%s'%(a,r,' PEAK %.2f'%p if p>.95 else '',' step x%.1f'%c if c>1.6 else '') for a,r,p,c in L))
