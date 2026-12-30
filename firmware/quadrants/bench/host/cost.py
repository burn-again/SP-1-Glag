import json,collections,numpy as np,glob
R=collections.defaultdict(list)
for f in sorted(glob.glob('dev_?.json')+glob.glob('note_n?.json')):
    # (a note maker is weighed inside the plain rhythm that calls it: an upper bound)
    for c,t,u in json.load(open(f))['rows']: R[t].append(c)
K=['RHY']*5+['NOTE']*4+['VOX']*5+['HIT']*3+['AIR']*5+['FX']*5; O={}
for i in range(27):
    # a block is 2 ms = 128000 cycles = 100 points
    v=[(np.mean(R[i<<4|h])/1280,np.max(R[i<<4|h])/1280) for h in range(3)]; O[i]=v
    print(i,K[i],' '.join('avg %.1f max %.1f |'%x for x in v))
json.dump(O,open('cost.json','w'))
