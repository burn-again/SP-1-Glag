# match loudness in advance: every part to its target, nothing over 0.7
import re; from rep import *
def g(i):
    r=one(i); x=np.fromfile(f'out/{i}.f32','<f4'); return r[3],np.percentile(np.abs(x),99.99)
if __name__=='__main__':
    G=[float(v.strip().rstrip("f")) for v in re.search(r'\{(.*)\}',open('gain.h').read()).group(1).split(",")]
    T=[-20]*17+[-24]*5+[-20]*5+[-19]*6; T[21]=-27; T[17]=-25; T[16]=-22
    for k in range(2):
        m=Pool(4).map(g,range(33)); G=[a*min(10**((t-l)/20),.62/p) for a,t,(l,p) in zip(G,T,m)]
        open('gain.h','w').write("/* loudness, worked out in advance */\nstatic const float GAIN[33] = {"+", ".join("%.3f"%v+"f" for v in G)+"};\n"); subprocess.run("gcc -O2 -w -fno-builtin -o nat nat.c lab.c",shell=True,check=True)
    print(open('gain.h').read())
