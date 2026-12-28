import glob,collections,json,gzip,sys,statistics as S
NM="C C# D Eb E F F# G Ab A Bb B".split(); G="pad low arp mel ans bass comp more kit hats wind siren hammer".split()
LANE="kick snare clap hat open ride rim tom brush bass comp".split()
nn=lambda m:NM[int(m)%12]+str(int(m)//12-1)
dl=lambda D:[x for x in D if x[0]<=0.6][-1][1]
def load(h,s):
    D=[];C=[];E=[];A=[];SE=[]
    for l in open(f"r/{h}_{s}.txt"):
        p=l.split()
        if p[0]=="D": D.append((float(p[1]),dict(x.split("=") for x in p[2:])))
        elif p[0]=="C": C.append((float(p[1]),int(p[2]),int(p[3]),[int(x) for x in p[5:12]],int(p[12])))
        elif p[0]=="E": E.append((float(p[1]),int(p[2]),int(p[3]),float(p[4]),float(p[5]),float(p[6]),int(p[7]),int(p[8])))
        elif p[0]=="A": A.append((int(p[1]),float(p[2]),int(p[3]),int(p[4]),float(p[5])))
        elif p[0]=="S": SE.append(tuple(float(x) for x in p[1:]))
    return D,C,E,A,SE
if __name__=="__main__":
    for h in [int(x) for x in sys.argv[1:]] or (0,2,3,4,5,6,7,8,9,10,11,12,15):
        own=7+h; R={s:load(h,s) for s in [own]+list(range(101,112))}
        D,C,E,A,SE=R[own]; T0=240
        st=(A[200][2]-A[20][2])/180; bar=A[100][3]
        print(f"\n===== {h:04b}  step {1/st:.4f}s  bpm {60*st/(4 if bar==16 else 2):.1f} bar {bar} steps = {bar/st:.2f}s")
        d=dl(D); print("  own deal:",{k:v for k,v in d.items() if k not in("adv","round")})
        for t,x in D[1:]: print("   ",t,"round",x["round"],"adv",x["adv"],"src",x["src"],"loop",x["loop"],"spread",x["spread"],"reg",x["reg"],"kmove",x["kmove"],"arc",x["arc"],"prog",x["ga"],x["gb"])
        print("  sources over 12 seeds:",collections.Counter(dl(R[s][0])["src"] for s in R),"progs",collections.Counter(dl(R[s][0])["ga"] for s in R))
        print("  chords own:"," ".join(f"{t:.0f}s:{nn(n[0]) if 1 else ''}" for t,_,_,n,_ in C if .4<=t<T0)[:420])
        same=[[(round(t,1),n[0]%12) for t,_,_,n,_ in R[s][1] if .4<=t<T0] for s in R]
        print("  chord lists identical across seeds:",sum(x==same[0] for x in same),"of 12; roots only:",sum([b for a,b in x]==[b for a,b in same[0]] for x in same))
        for g in range(13):
            f=lambda Ev,a=0,b=T0:[e for e in Ev if e[2]==g and e[1] in (0,2,3,5) and a<=e[0]<b]
            ev=f(E); r=[len(f(R[s][2]))/4 for s in R]
            if not max(r): continue
            line=f"  {G[g]:6s} per min own {len(ev)/4:.1f}, seeds {min(r):.1f}-{max(r):.1f}"
            no=[e for e in ev if e[1]==0]
            if no:
                p=collections.Counter(int(e[3]) for e in no); line+=f" | {nn(min(p))}-{nn(max(p))} {len(p)} pitches: "+" ".join(f"{nn(k)}x{v}" for k,v in p.most_common(9))
                L=sorted(e[5] for e in no); line+=f" | len {L[len(L)//10]:.2f}/{L[len(L)//2]:.2f}/{L[9*len(L)//10]:.2f}s"
                t=sorted(set(round(e[0],2) for e in no)); gaps=[b-a for a,b in zip(t,t[1:])]; line+=f" | longest gap {max(gaps or [0]):.1f}s"
                # does a bar come back exactly? (step in 2 bars, pitch) seen in the previous 2 bars / anywhere before
                W=2*bar; k=collections.defaultdict(set)
                for e in no: k[(e[7]-1)//W].add(((e[7]-1)%W,int(e[3])))
                ks=sorted(k); a=n=0; q=0
                for i in ks:
                    n+=len(k[i]); a+=len(k[i]&k.get(i-1,set())); q+=len(k[i]&k.get(i-2,set()))
                line+=f" | same as 2 bars ago {100*a/n:.0f}%, 4 bars {100*q/n:.0f}%"
            print(line)
        # the drums' grid: how likely each step of a bar (16 steps) has each lane, over all seeds
        H=collections.defaultdict(lambda:[0]*16); V=collections.defaultdict(list); nb=0
        for s in R:
            ev=[e for e in R[s][2] if e[1]==2 and e[0]<T0]; nb+=R[s][3][239][2]/16
            for e in ev: H[int(e[3])][(e[7]-1)%16]+=1; V[int(e[3])].append(e[4])
        for l in sorted(H): print(f"    {LANE[l]:6s}"," ".join(f"{100*x/nb:3.0f}" for x in H[l]),f"  vel {min(V[l]):.2f}-{max(V[l]):.2f}")
        if SE: print("  sections",SE[:14])
