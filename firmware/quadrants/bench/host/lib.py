# renders from the bench, and a few ways to look at them. First: gcc -O2 -w -fno-builtin -I.. -o mk mk.c ../lab.c
import subprocess,numpy as np,os,uuid
from multiprocessing import Pool
ID=dict(MOD=0,DEAL=9,PAR=18,STR=54,CHR=90,ENV=94,DRUM=104,TIME=108,BPM=112,ROOT=113,SCALE=114,CHORDS=115,ANSK=116,OCT=117,ELEV=119,RLEV=120,FAD=121,ROCK=125,MUTE=126)
RHY,NOTE,VOX,HIT,AIR,FX,ANS,ECHO,ROOM=range(9)
def ren(rig,sec=20,seed=7,sets=(),exe='./mk',all=0):
    p='/dev/shm/m'+uuid.uuid4().hex; e=dict(os.environ); 
    if all: e['MKB']='1'
    q=subprocess.run([exe,p,str(rig),str(sec),str(seed)]+['%d=%g'%s for s in sets],env=e,capture_output=True,text=True)
    if q.returncode or q.stderr: print('ERR',rig,sets,q.stderr[:300])
    x=np.fromfile(p,'<f4').reshape(-1,6 if all else 2); os.remove(p); return x
def loud(x): x=x[24000:]; return 10*np.log10((x**2).mean()+1e-12)
def spec(x):
    m=x if x.ndim==1 else x[:,:2].mean(1); m=m[24000:]; n=2048; f=np.abs(np.fft.rfft(m[:len(m)//n*n].reshape(-1,n)*np.hanning(n),axis=1))**2; e=np.geomspace(2,1024,25).astype(int); return 10*np.log10(np.array([f[:,e[k]:max(e[k]+1,e[k+1])].sum(1).mean() for k in range(24)])+1e-9)
def cent(x): m=x[24000:,:2].mean(1); f=np.abs(np.fft.rfft(m))**2; h=np.arange(len(f))*24000/len(m); return (f*h).sum()/f.sum()
