"""what one ringing note, bubble or drum costs, from the chip model and the engine's own count over the same blocks"""
import json,collections,numpy as np
R=collections.defaultdict(list)
for k in range(4):
    for c,t,u in json.load(open('ring_%d.json'%k))['rows']: R[t>>4].append(c)
D={t:np.mean(v)/1280 for t,v in R.items()}; T={int(l.split()[0]):[float(x) for x in l.split()[1:]] for l in open('ring.txt')}; J=json.load(open('mixes.json'))
N='- pick scan parab coh throat laws ribbon gendy rungler glow upright flute ep piano organ glass pulse nylon under conf'.split()
P=collections.defaultdict(list)
for j in range(20): P[j+1].append((D[j*100+2],T[j][2],0))
for r in J:
    t=T[1000+int(r)]
    for s,k,a in ((2,0,2),(6,1,3)):
        if t[k]: P[int(t[k])].append((J[r].get(str(s),0),t[a],int(r)))
V=[[0,0]]+[0]*20
for v in range(1,21):
    a=np.array(P[v]); best=None
    for idle in np.arange(.1,7,.05):
        n=a[:,1]; c=a[:,0]-idle; p=max(.8,float((c*n).sum()/max(1e-6,(n*n).sum()))); e=float(((c-p*n)**2).sum())+.02*(idle-.1)**2
        if best is None or e<best[0]: best=(e,round(float(idle),2),round(p,2))
    V[v]=[best[1],best[2]]; e=best[1]+best[2]*a[:,1]-a[:,0]; print(N[v],V[v],'err',np.round(e,1),'at',np.round(a[:,1],2))
A=[];b=[]
for j in range(20,32): A.append(T[j][5:12]); b.append(D[j*100+3])
for r in J:
    t=T[1000+int(r)]
    if sum(t[5:]) : A.append(t[5:12]); b.append(J[r].get('3',0))
A=np.array(A); b=np.array(b); from numpy.linalg import lstsq
x=lstsq(np.c_[A,np.ones(len(A))],b,rcond=None)[0]; print('drums body noise modes shaker string rungler gendy idle',np.round(x,2),'err max %.2f rms %.2f'%(np.abs(np.c_[A,np.ones(len(A))]@x-b).max(),np.sqrt(((np.c_[A,np.ones(len(A))]@x-b)**2).mean())))
B=[(D[j*100+4],T[j][4]) for j in (32,33,34)]+[(J[r]['4'],T[1000+int(r)][4]) for r in J if T[1000+int(r)][4]]; q=np.polyfit([y for _,y in B],[c for c,_ in B],1); print('bubbles',np.round(q,2),B)
json.dump(dict(v=V,d=[round(float(y),2) for y in x],b=[2.65,.12]),open('note.json','w'))
