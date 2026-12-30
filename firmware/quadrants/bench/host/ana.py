import numpy as np,sys,os,subprocess
from scipy.signal import lfilter,stft,resample_poly
SR=24000
def lufs(x,sr=SR):
    # K weighting at 48k
    y=resample_poly(x,48000//sr,1,axis=0) if sr!=48000 else x
    b1,a1=[1.53512485958697,-2.69169618940638,1.19839281085285],[1,-1.69065929318241,.73248077421585]
    b2,a2=[1,-2,1],[1,-1.99004745483398,.99007225036621]
    y=lfilter(b2,a2,lfilter(b1,a1,y,axis=0),axis=0); n=19200; h=4800
    p=np.array([np.sum(np.mean(y[i:i+n]**2,axis=0)) for i in range(0,len(y)-n,h)])
    l=-.691+10*np.log10(p+1e-12); g=p[l>-70]
    if not len(g): return -99
    r=-.691+10*np.log10(g.mean())-10; g=p[(l>-70)&(l>r)]; return -.691+10*np.log10(g.mean())
def feats(x,sr=SR):
    m=x.mean(1); f,t,Z=stft(m,sr,nperseg=1024,noverlap=768); P=np.abs(Z)**2
    ed=np.geomspace(40,11000,25); B=np.array([P[(f>=a)&(f<b)].sum(0) if ((f>=a)&(f<b)).any() else P[np.argmin(abs(f-a))] for a,b in zip(ed[:-1],ed[1:])])
    s=B.sum(1); s=s/s.sum(); L=10*np.log10(B+1e-9*B.max()+1e-20)
    flux=np.maximum(0,np.diff(L,axis=1)).mean(0); th=flux.mean()+1.5*flux.std(); on=((flux[1:-1]>th)&(flux[1:-1]>=flux[2:])&(flux[1:-1]>flux[:-2])).sum()/(len(m)/sr)
    e=10*np.log10(P.sum(0)+1e-12); e-=np.percentile(e,95); quiet=(e<-30).mean()
    env=np.sqrt(P.sum(0)); env/=env.mean()+1e-12; ms=np.abs(np.fft.rfft(env-env.mean(),8192))**2; mf=np.fft.rfftfreq(8192,256/sr); mb=np.geomspace(.2,40,9); M=np.array([ms[(mf>=a)&(mf<b)].sum() for a,b in zip(mb[:-1],mb[1:])]); M=M/M.sum()
    sm=P.mean(1); flat=np.exp(np.log(P[(f>80)&(f<6000)]+1e-14).mean(0))/ (P[(f>80)&(f<6000)].mean(0)+1e-14); w=P.sum(0); fl=(flat*w).sum()/w.sum()
    return dict(cent=float((f*sm).sum()/sm.sum()),spec=s,on=on,quiet=quiet,mod=M,flat=float(fl),dyn=float(np.percentile(e,95)-np.percentile(e,50)))
