# match loudness in advance: every part to its target, nothing over 0.62 but the odd peak
import re,subprocess,sys; from lib import *
TG={**{i:-21 for i in range(33,76)},50:-24,48:-23,53:-23,**{i:-22 for i in range(54,69)},**{i:-19.5 for i in range(69,75)},75:-21,**{i:-20 for i in range(76,89)},**{i:-22 for i in range(89,96)},**{i:-20 for i in range(96,104)}}
if len(sys.argv)>1: TG={i:TG[i] for i in range(int(sys.argv[1]),int(sys.argv[2]))}
def g(i): x=ren(i,70,7); return loud(x),np.percentile(np.abs(x),99.99)
if __name__=='__main__':
    G=[float(v.strip().rstrip("f")) for v in re.search(r'\{(.*)\}',open('../gain.h').read()).group(1).split(",")]
    for k in range(3):
        for i,(l,p) in zip(TG,Pool(4).map(g,TG)): G[i]=round(min(3.5,G[i]*min(10**((TG[i]-l)/20),.62/p)),3)
        open('../gain.h','w').write("/* loudness, worked out in advance */\nstatic const float GAIN[%d] = {"%len(G)+", ".join("%.3f"%v+"f" for v in G)+"};\n"); subprocess.run("gcc -O2 -w -fno-builtin -I.. -o mk mk.c ../lab.c",shell=True,check=True)
    print(G[33:]); print([ '%d %.1f %.2f'%(i,*x) for i,x in zip(TG,Pool(4).map(g,TG))])
