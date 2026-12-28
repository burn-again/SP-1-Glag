# nt/*.json -> one loop a speed, as long as its share of the flash lets it. It ends where the next four seconds are most like the four after its start: cut.py -> notes.json
import json,glob,bisect
SZ={0:7,1:4,2:3,3:3,4:6,5:3,6:7,7:4,8:3}; CAP={0:7000,1:4500,2:4500,-1:4500,-2:3500,-3:3500}; WIN=400
G={w:[int(p["f"][0]) for p in m["a"]] for w,m in json.load(open("settings.json")).items()}
LC=["PAD","PAD_OPEN","PAD_TREM","WIND","WIND_HZ","WIND_LOW","WIND_BAND","SIREN","SIREN_HZ","LEAD","BASS","COMP","DRUMS","HATS","OPEN","STIR"]
NEED={"PAD":0,"PAD_OPEN":0,"PAD_TREM":0,"WIND":10,"WIND_HZ":10,"WIND_LOW":10,"WIND_BAND":10,"SIREN":11,"SIREN_HZ":11,"COMP":6,"DRUMS":8,"HATS":9}
out={}; tot=0; rep=[]
for f in sorted(glob.glob("nt/*.json")):
    j=json.load(open(f)); k=j["k"]; g=G[j["code"]]; N=j["ticks"]
    ev=[[e[0],e[1],e[2],e[3]]+e[4:] for e in j["ev"] if e[2] in (0,1,2,3,5,6,7,8) and g[int(e[3])]!=-2 or e[2]==4]
    big=1.8 if j['code'] in ('0011','0100','1111') else 1.0
    for i,n in enumerate(LC):
        if n in ('PAD_TREM','STIR') or n in NEED and g[NEED[n]]==-2 or n=='BASS' and g[1]==g[5]==-2: j["ctl"][i]=[[0,j["ctl"][i][0][1]]]
    T=[e[0] for e in ev]
    pts=sorted(p[0] for c in j["ctl"]+j["sp"] if len(c)>1 for p in c)
    cum=[0]*(N+1)
    for e in ev: cum[e[0]+1 if e[0]<N else N]+=SZ[int(e[2])]
    for p in pts: cum[min(N,p+1)]+=3
    for i in range(N): cum[i+1]+=cum[i]
    on=[e for e in ev if int(e[2]) in (0,2,3,5,6,8)]; To=[e[0] for e in on]
    def sig(t): return [(e[0]-t,int(e[2]),int(e[3]),round(e[4])) for e in on[bisect.bisect_left(To,t):bisect.bisect_left(To,t+WIN)]]
    def like(x,y):
        if not x and not y: return 0.5
        u=list(y); h=0
        for d,a,b,c in x:
            for q in u:
                if abs(q[0]-d)<=2 and q[1:]==(a,b,c): h+=1; u.remove(q); break
        return 2*h/(len(x)+len(y))
    a=next((t for i,t in enumerate(To) if t>=300 and (i==0 or t-To[i-1]>=(8 if len(on)>900 else 25))),300)
    top=max((t for t in range(a+1,N-WIN) if cum[t]-cum[a]<=big*CAP[k]),default=N-1); s0=sig(a); best=(-1,-1,top)
    c=[t for t in sorted(set(To)) if a+0.55*(top-a)<=t<=top] or [top]
    for t in c:
        i=bisect.bisect_left(To,t); gap=t-To[i-1] if i else 0
        x=(round(like(s0,sig(t)),2),min(gap,200),t)
        if x>best: best=x
    b=best[2]
    def at(c,t):
        for p,q in zip(c,c[1:]):
            if p[0]<=t<=q[0]: return float("%.4g"%(p[1]+(q[1]-p[1])*(t-p[0])/max(1,q[0]-p[0])))
        return c[-1][1]
    def crop(c): return c if len(c)==1 else [[0,at(c,a)]]+[[p[0]-a,p[1]] for p in c if a<p[0]<b]+[[b-a,at(c,b)]]
    held={}
    for e in ev:
        if e[0]>=a: break
        if e[2]==4: held[e[3]]=e
    o={"at":a,"ticks":b-a,"start":[e[1:] for e in held.values()],"ev":[[e[0]-a]+e[1:] for e in ev if a<=e[0]<b],"ctl":[crop(c) for c in j["ctl"]],"sp":[crop(c) for c in j["sp"]],"bytes":cum[b]-cum[a]}
    out.setdefault(j["code"],{})[str(k)]=o; tot+=o["bytes"]; rep.append((j["code"],k,(b-a)/100,o["bytes"]/1024,best[0]))
json.dump(out,open("notes.json","w"),separators=(",",":"))
for w in out: print(w," ".join("%d:%.0fs/%.1fk/%.2f"%r[1:] for r in sorted(x for x in rep if x[0]==w)))
print("total KB %.0f"%(tot/1024))
