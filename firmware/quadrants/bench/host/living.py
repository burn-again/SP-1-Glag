# helpers for the living part
from lib import *
LIFE,LFO,LIV=131,134,154
FT=['none','low pass','SEM','Polivoks','resonant','notch','comb','low pass gate','mouth','chord']; DT=['none','cheby','fuzz','xor','tzfm','alias','divider','slew']; LT=['off','tide','slope','euclid','steps','wander','rungler','storm','bounce','nerve','breath','stairs']
CUT,RES,COL,AMT,DCOL,LEV=range(6)
def lfo(k,t,sp=None,sh=None,by=0,push=.5):
    o=[(LFO+5*k,t)]
    if sp is not None:o.append((LFO+5*k+1,sp))
    if sh is not None:o.append((LFO+5*k+2,sh))
    return o+[(LFO+5*k+3,by),(LFO+5*k+4,push)]
def liv(b,f=0,d=0,cut=None,res=None,col=None,amt=None,dc=None,order=0,cords=()):
    q=LIV+20*b; o=[]
    if f:o.append((q,f))
    if d:o.append((q+4,d))
    for k,v in ((1,cut),(2,res),(3,col),(5,amt),(6,dc)):
        if v is not None:o.append((q+k,v))
    if order:o.append((q+7,1))
    for c in range(4):
        s,t,dp=(cords[c] if c<len(cords) else (0,(0,1,3,5)[c],0)); o+=[(q+8+3*c,s),(q+9+3*c,t),(q+10+3*c,.5+dp/2)]
    return o
