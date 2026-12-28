#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# The Living LFO's rules on their own (../RULES.md): out of living_lfo.c and web/ll_synth.c, what decides which notes there are and when, and none of
# what makes a sound. It keeps every function and table that rules_hand.h needs, in the end, puts all that changes into one struct (so that there can be
# two of them) and writes rules_v23.h. The Living LFO itself is not touched.
#   python3 firmware/quadrants/sidec/rules.py
import os, re
D_ = os.path.dirname(os.path.abspath(__file__)) + "/"
V = D_ + "../../living_lfo/"

def strip(t):
    o=[];i=0;n=len(t)
    while i<n:
        c=t[i]
        if c=='"' or c=="'":
            j=i+1
            while t[j]!=c:
                j+=2 if t[j]=='\\' else 1
            o.append(t[i:j+1]);i=j+1
        elif t.startswith('/*',i):
            j=t.index('*/',i)+2;o.append(' ');i=j
        elif t.startswith('//',i):
            i=t.index('\n',i)
        else:
            o.append(c);i+=1
    t=''.join(o)
    t=re.sub(r'\\\n',' ',t)
    t=re.sub(r'[ \t]+\n','\n',t)
    return re.sub(r'\n{2,}','\n',t)
def cond(t,defs):
    """#ifdef etc.: defs maps a name to 1/0; others kept as they are"""
    out=[];st=[]                    # (known, taking, any)
    for l in t.split('\n'):
        m=re.match(r'\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b\s*(.*)',l)
        if not m:
            if all(s[1] for s in st):out.append(l)
            continue
        k,a=m.groups();a=a.strip()
        def ev(k,a):
            if k=='ifdef' and a in defs:return bool(defs[a])
            if k=='ifndef' and a in defs:return not defs[a]
            if k in('if','elif'):
                if re.fullmatch(r'\d+',a):return bool(int(a))
                if not re.sub(r'defined\s*\(?\s*(\w+)\s*\)?|&&|\|\||!|\(|\)|\s','',a) and all(x in defs for x in re.findall(r'defined\s*\(?\s*(\w+)',a)):
                    e=re.sub(r'defined\s*\(?\s*(\w+)\s*\)?',lambda q:str(bool(defs[q.group(1)])),a)
                    return bool(eval(e.replace('&&',' and ').replace('||',' or ').replace('!',' not ')))
            return None
        if k in('ifdef','ifndef','if'):
            v=ev(k,a)
            if v is None:
                if all(s[1] for s in st):out.append(l)
                st.append([0,1,1])
            else:st.append([1,v,v])
        elif k=='endif':
            s=st.pop()
            if not s[0] and all(x[1] for x in st):out.append(l)
        elif k=='else':
            s=st[-1]
            if s[0]:s[1]=not s[2]
            elif all(x[1] for x in st):out.append(l)
        else:
            s=st[-1]
            assert not s[0],l
            if all(x[1] for x in st):out.append(l)
    assert not st
    return '\n'.join(out)
def items(t):
    """top-level pieces: (kind, names, text)"""
    r=[];i=0;n=len(t)
    while i<n:
        while i<n and t[i] in ' \t\n;':i+=1
        if i>=n:break
        if t[i]=='#':
            j=t.find('\n',i);j=n if j<0 else j
            r.append(t[i:j]);i=j;continue
        j=i;d=0;p=0;fn=False
        while True:
            c=t[j]
            if c=='"' or c=="'":
                j+=1
                while t[j]!=c:j+=2 if t[j]=='\\' else 1
            elif c in'([':p+=1
            elif c in')]':p-=1
            elif c=='{':
                if d==0 and re.search(r'\)\s*$',t[i:j]):fn=True
                d+=1
            elif c=='}':
                d-=1
                if d==0 and fn:j+=1;break
            elif c==';' and d==0 and p==0:j+=1;break
            j+=1
        r.append(t[i:j]);i=j
    return r
D={'LL_LEAN':0,'LL_DEVICE':0,'LL_DBG':0,'LL_TUNE':0,'LL_LAB':0,'LL_NOTES':0,'__cplusplus':0}
def src(p):return cond(strip(open(V+p).read()),D)
# header: types and tables
hdr=src('living_lfo.h'); shd=src('web/ll_synth.h'); eng=src('living_lfo.c'); zt=src('ll_zeta_table.h'); syn=src('web/ll_synth.c')
def fname(it):
    h=it.split('{')[0]
    m=re.match(r'(?:static\s+)?(?:inline\s+)?(?:const\s+)?[\w\s\*]*?\b(\w+)\s*\([^;=]*\)\s*$',h.strip())
    return m.group(1) if m and it.rstrip().endswith('}') and not re.match(r'\s*(typedef|enum|struct|union)\b',it) else None
def decls(it):
    """a variable statement: (qualifiers+type, [(name, dims, init)])"""
    s=it.rstrip(';').strip()
    m=re.match(r'((?:static|const|volatile|unsigned|signed)\s+)*',s)
    # struct with a body
    m2=re.match(r'((?:(?:static|const)\s+)*struct\s*\w*\s*\{)',s)
    if m2:
        d=0
        for i,c in enumerate(s):
            if c=='{':d+=1
            if c=='}':
                d-=1
                if d==0:break
        ty=s[:i+1];rest=s[i+1:]
    else:
        m=re.match(r'((?:(?:static|const|volatile|unsigned|signed|extern)\s+)*(?:struct\s+)?\w+\s*(?:const\s*)?\**\s*(?:const\s+)?)',s)
        ty=m.group(1);rest=s[m.end():]
        if not re.match(r'\w',rest):           # the type ate the name
            m=re.match(r'((?:(?:static|const|volatile)\s+)*(?:unsigned|signed)\s+)',s);ty=m.group(1);rest=s[m.end():]
    out=[];d=0;b=''
    for c in rest+',':
        if c in'([{':d+=1
        if c in')]}':d-=1
        if c==',' and d==0:
            out.append(b.strip());b=''
        else:b+=c
    r=[]
    for o in out:
        m=re.match(r'(\**\s*\w+)\s*((?:\[[^\]]*\])*)\s*(?:=\s*(.*))?$',o,re.S)
        assert m,(it[:200],o)
        r.append((m.group(1),m.group(2),m.group(3)))
    return ty,r
class I:pass
def parse(t,where):
    L=[]
    for it in items(t):
        x=I();x.t=it;x.w=where;x.f=fname(it);x.vars=[];x.mut=0;x.names=set()
        if it.startswith('#'):
            m=re.match(r'#\s*define\s+(\w+)',it)
            x.names={m.group(1)} if m else set();x.k='pp'
        elif x.f:x.k='fn';x.names={x.f}
        elif it.startswith('typedef') or re.match(r'\s*(enum|struct)\s*\w*\s*\{',it):
            x.k='ty'
            if it.startswith('typedef'):x.names={re.search(r'(\w+)\s*;$',it).group(1)}
            for m in re.finditer(r'enum\s*(\w*)\s*\{(.*?)\}',it,re.S):
                x.names|={re.match(r'\s*(\w+)',q).group(1) for q in m.group(2).split(',') if re.match(r'\s*\w',q)}
        elif it.startswith('extern') or (re.search(r'\)\s*;$',it) and '=' not in it and '[' not in it.split('(')[0]):x.k='pt';x.names=set()
        else:
            x.k='var';x.ty,x.vars=decls(it);x.names={re.sub(r'\W','',n) for n,_,_ in x.vars}
            x.mut='const' not in x.ty
        L.append(x)
    return L
hand=open(D_+'rules_hand.h').read()
fields=re.search(r'/\*FIELDS\n(.*?)\*/\n',hand,re.S).group(1);body=re.sub(r'/\*FIELDS\n.*?\*/\n','',hand,flags=re.S)
bodyc=strip(body)
shed=open(D_+'shed.h').read()
gv=src('web/ll_gv.h')
E_=parse(hdr,'h')+parse(zt,'z')+parse(eng,'e'); S_=parse(shd,'sh')+parse(gv,'g')+parse(syn,'s')+parse(strip(shed),'s')
mine={x.f for x in parse(bodyc,'m') if x.f}|{'sl','slot'}
NOT={'glog','glog_late','retrig','eng','ls_init'}
L=[]
seenE={n:x for x in E_ for n in x.names}
ren={}
for x in S_:
    for n in x.names:
        if n in seenE and x.k!='pp':
            if re.sub(r'\s+',' ',seenE[n].t)==re.sub(r'\s+',' ',x.t):x.k='dup'
            else:ren[n]='s_'+n
def rn(t):
    for a,b in ren.items():t=re.sub(r'(?<![\w.>])'+a+r'\b',b,t)
    return t
for x in S_:
    if x.k=='dup':continue
    if ren:
        x.t=rn(x.t);x.names={ren.get(n,n) for n in x.names}
        if x.f:x.f=ren.get(x.f,x.f)
        if x.k=='var':x.ty,x.vars=decls(x.t)
    L.append(x)
L=[x for x in E_ if x.k not in('pt',)]+[x for x in L if x.k!='pt']
L=[x for x in L if not(x.k=='pp' and re.match(r'#\s*(ifndef|ifdef|if|endif|else|include|undef|elif)',x.t))]
L=[x for x in L if not (x.names&mine and (x.f or 'sl' in x.names or 'slot' in x.names))]
L=[x for x in L if not (x.names&NOT and x.k in('fn','var'))]
# sound only: out of what is kept
def clean(t):
    t=re.sub(r'\bglog(_late)?\([^;]*\);','(void)0;',t)
    t=re.sub(r'\bretrig\([^;]*\);','(void)0;',t)
    t=re.sub(r'\bdr\[[^;{}]*?\]\.(dec|len|f0|dir)\s*=[^;]*;','(void)0;',t)
    t=re.sub(r'\bdr\[L_KICK\]\.env < 0\.05f','1',t)
    t=re.sub(r'\bsl\[\w+\]\.(?!amp|age)\w+(\[\w+\])?\s*[*+-]?=[^;]*;','(void)0;',t)
    t=re.sub(r'\bbass_att_add = [^;]*;','(void)0;',t)
    t=re.sub(r'\bent_loud = [^;]*;','(void)0;',t)
    t=re.sub(r'if \(sl\[i\]\.gate != 0x7fffffff\)\s*\(void\)0;','',t)
    t=t.replace('eng ? eng->out.harmony : -1','eng->out.harmony').replace('if (!eng)\n\t\treturn;','')
    t=re.sub(r'\beng && ','',t);t=re.sub(r' && eng\b(?!->)','',t);t=re.sub(r' \|\| !eng\b','',t);t=re.sub(r'if \(eng\)\s*\n','if (1)\n',t)
    return t
for x in L:
    if x.w=='s' and x.k=='fn':
        x.t=clean(x.t)
        if re.search(r'\bint cur\b',x.t):x.t=re.sub(r'\bcur\b','c0',x.t)
        if re.search(r'\bfloat tgt\b',x.t):x.t=re.sub(r'\btgt\b','aim',x.t)
by={}
for x in L:
    for n in x.names:by.setdefault(n,[]).append(x)
keep=set();todo=set(re.findall(r'\w+',bodyc+fields))
done=set()
while todo:
    n=todo.pop()
    if n in done:continue
    done.add(n)
    for x in by.get(n,[]):
        if id(x) in keep:continue
        keep.add(id(x))
        todo|=set(re.findall(r'\w+',x.t if x.k!='var' or not x.mut else ' '.join([x.ty]+[d for v,d,_ in x.vars if re.sub(r'\W','',v)==n])))-done
K=[x for x in L if id(x) in keep]
# state: one struct
mut=[]
for x in K:
    if x.k=='var' and x.mut:
        for v,d,i in x.vars:
            n=re.sub(r'\W','',v)
            if n in done:mut.append((n,re.sub(r'\bstatic\s+','',x.ty).strip(),d,i))
names=[m[0] for m in mut]
extra=['sl']
pat=re.compile(r'(?<![\w.>])('+'|'.join(sorted(set(names+extra),key=len,reverse=True))+r')\b')
o=['/* made by rules.py out of living_lfo.c and web/ll_synth.c: not to be changed by hand */']
def proto(t):return re.sub(r'\s+',' ',t.split('{')[0]).strip()+';'
stat=lambda t:t if re.match(r'static\b',t) else 'static '+t
for x in K:
    if x.k=='pp':o.append(x.t)
for x in K:
    if x.k=='ty':o.append(x.t)
for x in K:
    if x.k=='var' and not x.mut:o.append(stat(x.t))
fn=[]
for x in K:
    if x.k!='fn':continue
    t=x.t
    for m in list(re.finditer(r'\n[ \t]*static (?!const)([^;]*;)',t)):
        ty,vs=decls(m.group(1));assert len(vs)==1
        n,d,i=vs[0];q=x.f+'_'+n
        t=t.replace(m.group(0),'');t=re.sub(r'(?<![\w.>])'+n+r'\b','R->'+q,t)
        mut.append((q,ty.strip(),d,i))
    if x.w=='s':
        t=re.sub(r'(?<![\w.>])eng\b','(&R->E)',t)
        t=pat.sub(r'R->\1',t)
    t=stat(re.sub(r'\n\s*\(void\)0;(?=\n)',lambda m:m.group(0),t))
    fn.append(t)
o.append('typedef struct {\n'+re.sub(r'//(.*)',r'/*\1 */',fields))
for n,ty,d,i in mut:o.append('\t%s %s%s;'%(ty,n,d))
o.append('} rules;\nstatic rules *R;')
o.append('static void out_(int kind, int g, float a, float b, float c, float v, uint32_t no, int wait);')
o+=[proto(t) for t in fn]
o+=[stat(proto(x.t)) for x in parse(bodyc,'m') if x.f]
o+=fn
o.append('static void rules_first(void)\n{')
for n,ty,d,i in mut:
    if i is None or re.fullmatch(r'0|0\.0f|\{0\}',i):continue
    if i.startswith('{'):
        o.append('\t{\n\t\tstatic const %s v[] = %s;\n\t\tfor (unsigned i = 0; i < sizeof v / sizeof *v; i++)\n\t\t\tR->%s[i] = v[i];\n\t}'%(ty,i,n))
    else:o.append('\tR->%s = %s;'%(n,i))
o.append('}')
t='\n'.join(o)+'\n'
def once(a,b):
    global t
    assert t.count(a)==1,(t.count(a),a)
    t=t.replace(a,b)
once('#define LL_QUEUE 48\n','#define LL_QUEUE 20\n')                  # (8 at most in ten minutes of each piece)
once('\tll_scene scene[LL_NSCENE], orig, home;\n','')                # (nobody saves or recalls a place)
t=re.sub(r'\nstatic void snap\([^\n]*;\n','\n',t)
t=re.sub(r'\nstatic void snap\(.*?\n\}\n','\n',t,flags=re.S)
t=re.sub(r'\n\t+snap\(e, &e->\w+(\[\w+\])?\);','',t)
assert 'snap(' not in t and '->scene[' not in t
open(D_+'rules_v23.h','w').write(t)
print(len(fn), 'functions,', len(names), 'things that change')
