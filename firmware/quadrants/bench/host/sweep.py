import sys; from ana import *; from multiprocessing import Pool
def ren(tag,i,f=(-1,)*4,rock=None,seed=77,sec=14):
    p=f'/dev/shm/{tag}.f32'; a=['./nat',p,str(i),str(sec)]+[str(v) for v in f]+[str(rock if rock is not None else 0),str(seed)]; subprocess.run(a,check=True); x=np.fromfile(p,'<f4').reshape(-1,2); os.remove(p); return x
def dist(a,b): # spectrum (weighted dB), modulation, onsets, loudness
    A,B=10*np.log10(a['spec']+1e-5),10*np.log10(b['spec']+1e-5); w=np.maximum(a['spec'],b['spec'])**.3; ds=np.sqrt((w*(A-B)**2).sum()/w.sum())/6
    dm=np.abs(np.sqrt(a['mod'])-np.sqrt(b['mod'])).sum()*1.5; do=abs(np.log2((a['on']+.3)/(b['on']+.3)))*.8; dl=abs(a['L']-b['L'])/6
    return ds+dm+do+dl
def F(x): f=feats(x); f['L']=lufs(x); f['pk']=float(np.abs(x).max()); return f
def job(i):
    t=f's{i}'; base=F(ren(t,i)); alt=F(ren(t,i,seed=1234)); nf=dist(base,alt); o=[]; ex=[]
    for k in range(4):
        r=[]
        for v in (0,1):
            f=[-1]*4; f[k]=v; q=F(ren(t,i,f)); r.append(q); ex.append((q['L'],q['pk']))
        o.append(dist(r[0],r[1]))
    D=[]
    for v in range(-3,4):
        if v: q=F(ren(t,i,rock=v)); D.append(dist(base,q)); ex.append((q['L'],q['pk']))
    return i,nf,o,D,ex
if __name__=='__main__':
    ids=range(*map(int,sys.argv[1:3]))
    for i,nf,o,D,ex in Pool(int(sys.argv[3])).imap(job,ids):
        print('%2d floor %.1f | faders %s | deals %s | L %s | pk %.2f'%(i,nf,' '.join('%.1f'%v for v in o),' '.join('%.1f'%v for v in D),' '.join('%.0f'%a for a,b in ex),max(b for a,b in ex)))
