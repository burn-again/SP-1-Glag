# is every new control audible? low against high, same seed; below 1.5 is weak
from living import *; import audible as has
SRC=['voice','','hits']; J=[]
B={0:77,2:77,4:77}
def pre(b): return OFF+([(I,0) for I in (6,3,4)] if b==0 else [(126,1),(127,1),(129,1)] if b==2 else [])+[(121,.5)]
OFF=[(LIV+20*b+k,0) for b in range(5) for k in (0,4,8,11,14,17)]
for b in (0,2,4):
    for f in range(1,10):
        for k,n in ((1,'cut'),(2,'res'),(3,'col')): J.append(('%s %s %s'%({0:'voice',2:'hits',4:'all'}[b],FT[f],n),77,pre(b)+liv(b,f=f)+[(LIV+20*b+k,.12)],pre(b)+liv(b,f=f)+[(LIV+20*b+k,.88)]))
    for d in range(1,8):
        for k,n in ((5,'amt'),(6,'dcol')): J.append(('%s %s %s'%({0:'voice',2:'hits',4:'all'}[b],DT[d],n),77,pre(b)+liv(b,d=d,amt=.6)+[(LIV+20*b+k,.08)],pre(b)+liv(b,d=d,amt=.6)+[(LIV+20*b+k,.92)]))
for t in range(1,12):
    q=lambda sp,sh: pre(0)+liv(0,f=1,cut=.45,res=.6,cords=[(1,0,.9)])+lfo(0,t,sp,sh)
    J.append(('lfo %s speed'%LT[t],77,q(.15,None),q(.75,None))); J.append(('lfo %s shape'%LT[t],77,q(None,.08),q(None,.95)))
for s in range(1,13): J.append(('source %d'%s,77,pre(0)+lfo(0,1)+lfo(1,4)+lfo(2,7)+lfo(3,8)+liv(0,f=1,cut=.45,cords=[(s,0,-.9)]),pre(0)+lfo(0,1)+lfo(1,4)+lfo(2,7)+lfo(3,8)+liv(0,f=1,cut=.45,cords=[(s,0,.9)])))
if __name__=='__main__':
    R=Pool(3).map(has.job,J,chunksize=2); R.sort(key=lambda r:r[1][0]); print(len(R)); print(' | '.join('%s %.1f (%.1f)'%(n,*d) for n,d in R if d[0]<2.2))
