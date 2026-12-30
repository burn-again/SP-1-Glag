# helpers for the drums that drive. First: gcc -O2 -w -fno-builtin -I.. -o notes notes.c
from lib import *
import sys
DR=254; W=dict(SRC=0,RATE=1,SHIFT=2,COMB=3,SEND=4,T1=5,A1=6,S1=7,D1=8,T2=9,A2=10,S2=11,D2=12,TURN=13,WHO=14,MOT=15,ARP=16,ASRC=17,RANGE=18,OCT=19,LEV=20,LEN=21); NW=22
def w(l,**k): return [(DR+1+l*NW+W[a],v) for a,v in k.items()]
def notes(rig,sec,sets,seed=5):
    q=subprocess.run(['./notes',str(rig),str(sec),str(seed)]+['%d=%g'%s for s in sets],capture_output=True,text=True).stdout.split('\n'); return [list(map(float,x.split())) for x in q if x]
def rel(a,b): d=a-b; return 10*np.log10(((d**2).mean()+1e-14)/((a**2).mean()+1e-14))
