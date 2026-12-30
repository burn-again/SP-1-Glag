# does every control do something one can hear? each one low, then high, in a place where it applies; how far apart the two sound (dB, spectrum; loudness; how it moves)
from lib import *
import sys
def feat(rig,sets,sec=26):
    a=[]
    for sd in (3,4):
        x=ren(rig,sec,sd,sets); m=x.mean(1)[12000:]; e=20*np.log10(np.sqrt((m[:len(m)//600*600].reshape(-1,600)**2).mean(1))+1e-4); w=np.abs(np.fft.rfft(e-e.mean()))[1:120]/len(e); side=10*np.log10(((x[:,0]-x[:,1])**2).mean()+1e-9); a.append((spec(x),loud(x),e.std(),w,side,np.sort(e)[::20]))
    return a
def dist(A,B): 
    d=lambda p,q: np.abs(p[0]-q[0]).mean()+abs(p[1]-q[1])+abs(p[2]-q[2])+20*np.abs(p[3]-q[3]).mean()+.15*abs(p[4]-q[4])+np.abs(p[5]-q[5]).mean()
    return min(d(p,q) for p,q in zip(A,B)), max(d(A[0],A[1]),d(B[0],B[1]))
def job(j): n,rig,lo,hi=j; return n,dist(feat(rig,lo),feat(rig,hi))
J=[]; N=[10,15,21,6,6,9,21,9,8]
sel=sys.argv[1:] or ['par','strip','env','time','key']
if 'par' in sel:
    for s,base in ((RHY,69),(NOTE,69),(VOX,69),(HIT,69),(AIR,69),(FX,69),(ECHO,69),(ROOM,69)):
        for m in range(1,N[s]):
            pre=[(s,m)] + ([(I,0) for I in (HIT,AIR,FX)] if s in (NOTE,VOX) else [(AIR,0)] if s!=AIR else [])
            if s in (ECHO,ROOM): pre+=[(121,.6)]+([(ROOM,0),(119,.7)] if s==ECHO else [(ECHO,0),(120,1)])
            if s==AIR: pre+=[(123,.8),(121,.0)]
            for k in range(4): J.append(('%d.%d.%d'%(s,m,k),base,pre+[(18+s*4+k,.03)],pre+[(18+s*4+k,.97)]))
if 'strip' in sel:
    for b,mu in ((0,(127,128,129)),(1,(126,128,129)),(2,(126,127,129)),(3,(126,127,128))):
        pre=[(i,1) for i in mu]
        for k in range(7): 
            if k in (3,4): continue
            J.append(('strip %d.%d'%(b,k),69,pre+[(54+b*9+k,.1)],pre+[(54+b*9+k,.8)]))
        for k in (7,8) if b>1 else (): J.append(('strip %d.%d'%(b,k),69,pre+[(54+b*9+7,.7),(54+b*9+k,.1)],pre+[(54+b*9+7,.7),(54+b*9+k,.9)]))
        for c in range(1,9): J.append(('char %d.%d amount'%(b,c),69,pre+[(90+b,c),(57+b*9,0)],pre+[(90+b,c),(57+b*9,.7)])); J.append(('char %d.%d color'%(b,c),69,pre+[(90+b,c),(57+b*9,.7),(58+b*9,.05)],pre+[(90+b,c),(57+b*9,.7),(58+b*9,.95)]))
if 'env' in sel:
    for v in range(1,14):
        pre=[(2,v),(3,0),(4,0),(127,1),(6,0)]
        for k,(a,b) in enumerate(((.004,.8),(.2,6),(0,.8),(.05,3),(.1,3))): J.append(('env %d.%d'%(v,k),69,pre+([(96,.7)] if k>2 else [])+[(94+k,a)],pre+([(96,.7)] if k>2 else [])+[(94+k,b)]))
if 'time' in sel:
    for k in range(4): J.append(('time %d'%k,69,[(108+q,0) for q in range(4)],[(108+q,0) for q in range(4)]+[(108+k,.95)]))
    J+= [('bpm',69,[(112,60)],[(112,110)]),('oct',69,[(117,-1)],[(117,1)]),('oct2',69,[(118,-1)],[(118,1)]),('echo level',69,[(119,.05)],[(119,.9)]),('room level',69,[(120,.05)],[(120,.9)])]
if 'key' in sel:
    J+=[('chords %d'%c,40,[(115,0),(112,160)],[(115,c),(112,160)]) for c in range(1,11)]+[('ansk %d'%c,75,[(6,7),(1,12)],[(6,7),(1,12),(116,c)]) for c in range(1,5)]
if __name__=='__main__':
    R=Pool(4).map(job,J,chunksize=2); R.sort(key=lambda r:r[1][0]); print(len(R)); print(' | '.join('%s %.1f (%.1f)'%(n,*d) for n,d in R if d[0]<1.6))
