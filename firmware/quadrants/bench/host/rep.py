import sys,numpy as np; from ana import *; from multiprocessing import Pool
def one(i):
    subprocess.run(['./nat',f'out/{i}.f32',str(i),'40'],check=True); x=np.fromfile(f'out/{i}.f32','<f4').reshape(-1,2)
    d=np.abs(np.diff(x.mean(1),n=2)); loc=np.convolve(d,np.ones(241)/241,'same')+2e-3; F=feats(x)
    return i,np.isfinite(x).all(),np.abs(x).max(),lufs(x),F['cent'],F['on'],F['quiet'],F['flat'],F['dyn'],(d/loc).max(),np.sqrt((x[:,0]-x[:,1]).var()/((x.mean(1)).var()+1e-12))
if __name__=='__main__':
    ids=[int(a) for a in sys.argv[1:]] or range(33)
    for r in Pool(4).map(one,ids,chunksize=1): print('%2d fin%d pk%.2f L%.1f cent%5.0f on%.1f quiet%.2f flat%.3f dyn%.1f click%.0f side%.2f'%r)
