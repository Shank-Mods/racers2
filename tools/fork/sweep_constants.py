"""Find unmapped string and float constants used by draft functions.

For each STUB in the last compare.py report, lines where the rebuilt code
loads a (STRING)/(FLOAT) the original loads from an unknown address are
checked byte for byte in both executables. Verified addresses are written to
sweep_found.json (or the path given) for adding to reccmp/strings.csv and
reccmp/floats.csv. Check each for duplicates first: a second copy of the same
string can move a datacmp alias.
"""
import json,re,struct,sys,csv,collections,os
from _common import RECCMP, REBUILT_EXE, REPORT, original_exe
import capstone
from capstone import x86
OUT=sys.argv[1] if len(sys.argv)>1 else 'sweep_found.json'
def load(p):
    b=open(p,'rb').read(); pe=struct.unpack_from('<I',b,0x3c)[0]; opt=pe+24
    base=struct.unpack_from('<I',b,opt+28)[0]; n=struct.unpack_from('<H',b,pe+6)[0]
    so=opt+struct.unpack_from('<H',b,pe+20)[0]; secs=[]
    for i in range(n):
        nm,vs,va,rs,ro=struct.unpack_from('<8sIIII',b,so+40*i); secs.append((base+va,max(vs,rs),ro,rs))
    def rd(a,n):
        for v,s,ro,rs in secs:
            if v<=a<v+s:
                o=ro+(a-v)
                return b[o:o+n] if a-v+n<=rs else None
        return None
    return rd
orig=load(original_exe()); reb=load(REBUILT_EXE)
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); md.detail=True
def addrs(rd,a):
    code=rd(a,16)
    if code is None: return []
    ins=next(md.disasm(code,a),None)
    if ins is None: return []
    out=[]
    for op in ins.operands:
        if op.type==x86.X86_OP_MEM and op.mem.base==0 and op.mem.index==0: out.append((op.mem.disp & 0xffffffff, op.size))
        elif op.type==x86.X86_OP_IMM and op.imm>0x400000: out.append((op.imm & 0xffffffff, None))
    return out
def cstr(rd,a):
    s=b''
    for k in range(4096):
        c=rd(a+k,1)
        if c is None: return None
        if c==b'\0': return s
        s+=c
    return None
known=set()
for fn in ('strings.csv','floats.csv'):
    for r in csv.DictReader(open(os.path.join(RECCMP,fn))): known.add(int(r['address'],16))
d=json.load(open(REPORT))['data']
found={}; conflicts=set(); rejected=collections.Counter(); touched=collections.defaultdict(set)
for f in d:
    if not f.get('stub'): continue
    for h in f.get('diff',[]):
        for blk in h[1]:
            o=blk.get('orig',[]); r=blk.get('recomp',[])
            if len(o)!=len(r): continue
            for (oa,ot),(ra,rt) in zip(o,r):
                m=re.search(r'\((STRING|FLOAT)\)',rt)
                if not m: continue
                kind=m.group(1)
                oo=addrs(orig,int(oa,16)); rr=addrs(reb,int(ra,16))
                if len(oo)!=len(rr) or not oo: rejected['operand shape']+=1; continue
                for (x,xs),(y,ys) in zip(oo,rr):
                    if x in known: continue
                    if kind=='STRING':
                        a=cstr(orig,x); b=cstr(reb,y)
                        if a is None or b is None or a!=b or not a: rejected['string bytes differ']+=1; continue
                        if orig(x-1,1) not in (b'\0',): rejected['not string start']+=1; continue
                        ent=('string',len(a)+1)
                    else:
                        size=xs or 4
                        if size not in (4,8): rejected['float size']+=1; continue
                        a=orig(x,size); b=reb(y,size)
                        if a is None or a!=b: rejected['float bytes differ']+=1; continue
                        ent=('float',size)
                    if x in found and found[x]!=ent: conflicts.add(x)
                    found[x]=ent; touched[x].add(f['name'])
for x in conflicts: found.pop(x,None)
print('strings',sum(1 for v in found.values() if v[0]=='string'),'floats',sum(1 for v in found.values() if v[0]=='float'),'conflicts',len(conflicts),'rejected',dict(rejected))
print('drafts touched',len({n for x in found for n in touched[x]}))
json.dump({'%08x'%k:v for k,v in sorted(found.items())},open(OUT,'w'))
