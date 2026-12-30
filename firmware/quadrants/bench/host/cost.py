import json,collections,numpy as np
R=collections.defaultdict(list); keys=None
for k in range(4):
    d=json.load(open('dv_%d.json'%k)); keys=[x for x in d if x!='rows']
    for c,t,u in d['rows']: R[t].append(c)
o={'rig':{},'chr':{},'snd':{}}
for j in range(125):
    v=[(np.mean(R[j<<4|h])/1280,np.max(R[j<<4|h])/1280) for h in range(3) if R[j<<4|h]]
    a=round(v[0][0],2),round(max(x[1] for x in v),1); b=round(max(x[0] for x in v),2)
    if j<75:o['rig'][j]=a+(b,)
    elif j<86:o['chr'][j-75]=a
    else:o['snd'][j-85]=a
json.dump(o,open('cost.json','w')); print(keys)
for k in o: print(k,' '.join('%s:%s'%(a,'/'.join(map(str,b))) for a,b in o[k].items()))
# the parts no tile stars, and tile 75 whole
d=json.load(open('dv_rest.json')); R=collections.defaultdict(list)
for c,t,u in d['rows']: R[t].append(c)
for j,n in enumerate(('plain clock','slow clock','pluck','plain drums','tile 75')): print(n,[(round(np.mean(R[j<<4|h])/1280,2),round(np.max(R[j<<4|h])/1280,1)) for h in range(3) if R[j<<4|h]])
