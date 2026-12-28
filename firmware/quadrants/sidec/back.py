# notes.json -> d/L<code>_<k>.h, the form weigh.c and host.c read: back.py K TICKS (goes round the loop)
import json,sys
K=sys.argv[1]; J=json.load(open("notes.json")); G=json.load(open("settings.json"))
F=lambda x:"%.8gf"%x if "." in "%.8g"%x or "e" in "%.8g"%x else "%.8g.0f"%x
for w,o in J.items():
    o=o[K]; m=G[w]; L=o["ticks"]; N=int(sys.argv[2])-o["at"] if int(sys.argv[2])>1 else 3000
    by={}
    for e in o["ev"]: by.setdefault(e[0],[]).append(e[1:])
    def curve(c):
        if len(c)==1: return [c[0][1]]*L
        y=[]
        for p,q in zip(c,c[1:]): y+= [p[1]+(q[1]-p[1])*i/(q[0]-p[0]) for i in range(q[0]-p[0])]
        return y
    C=[curve(c) for c in o["ctl"]]; S=[curve(c) for c in o["sp"]]
    ev=[];at=[0]
    for t in range(N):
        i=t%L; x=(o["start"] if i==0 else [])+by.get(i,[]); ev+=x; at.append(len(ev))
    s="enum { HARB = %d, WARM = 0, MEAS = %d };\nstatic const float EV[] = {"%(m["h"],N)+"".join(F(v)+"," for e in ev for v in e)+"0};\nstatic const uint16_t AT[] = {"+",".join(map(str,at))+"};\n"
    s+="static const float CTL_[][16] = {"+"".join("{"+",".join(F(c[t%L]) for c in C)+"}," for t in range(N))+"};\nstatic const float SP[][6] = {"+"".join("{"+",".join(F(c[t%L]) for c in S)+"}," for t in range(N))+"};\n"
    s+="static const float SET[17][14] = {"+",".join("{"+",".join(F(v) for v in p["f"])+"}" for p in m["a"])+"};\nstatic const float WD[] = {"+",".join(F(v) for v in [m["w"][0],m["w"][1],m["w"][2] or 1,m["w"][3] or 1,m["x"]["room"],m["x"]["echo"]])+"};\n"
    open("d/L%s_%s.h"%(w,K),"w").write(s)
