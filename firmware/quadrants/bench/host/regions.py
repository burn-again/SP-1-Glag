# the parts of the engine's memory that say what it is up to: everything but the sound buffers and one fixed table
import re,hashlib,json
OUT={'eb','cap','tape','rm','LDL','sg','sdl','sn','l','r'}
def symbols(path='lab.map'):
    S=[]
    for q in open(path):
        m=re.match(r'\s*([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+\S.*\(\.(bss|data)\.?([^)]*)\)',q)
        if m and int(m.group(2),16): S.append((m.group(4),int(m.group(1),16),int(m.group(2),16)))
    return sorted(S,key=lambda s:s[1])
def regions():
    M=[]
    for n,a,z in symbols():
        if n in OUT: continue
        if M and a-(M[-1][0]+M[-1][1])<16: M[-1][1]=a+z-M[-1][0]
        else: M.append([a,z])
    for m in M: e=(m[0]+m[1]+3)&~3; m[0]&=~3; m[1]=e-m[0]
    assert all(M[i][0]+M[i][1]<=M[i+1][0] for i in range(len(M)-1)); assert not {s[0] for s in symbols()}.isdisjoint(OUT)
    return M,hashlib.md5(open('lab.wasm','rb').read()).hexdigest()[:8]
if __name__=='__main__': M,e=regions(); print(e,len(M),sum(m[1] for m in M))
