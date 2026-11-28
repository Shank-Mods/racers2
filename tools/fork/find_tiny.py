"""List tiny unannotated functions (bare ret, getters, setters, tail jumps).

These are the cheapest functions to write. Each entry gives the bytes, the
nearest annotated neighbour (the likely source file) and any PS2 name.
Writes tiny.json (or the path given).
"""
import csv,json,re,os,collections,bisect,capstone,sys
from _common import ROOT, RECCMP, SRC, NAME_MAP, original_exe
R=ROOT
OUT=sys.argv[1] if len(sys.argv)>1 else 'tiny.json'
inv=sorted((int(r['address'],16),r['thunk']=='true') for r in csv.DictReader(open(os.path.join(RECCMP,'function-inventory.csv'))))
size={a:(inv[i+1][0]-a) for i,(a,_) in enumerate(inv[:-1])}
annot={}
for dp,_,fs in os.walk(SRC):
    for fn in fs:
        p=os.path.join(dp,fn)
        for m in re.finditer(r'// (?:FUNCTION|STUB|LIBRARY): LEGORACERS2 0x([0-9a-f]+)',open(p,errors='ignore').read()): annot[int(m.group(1),16)]=os.path.relpath(p,R)
keys=sorted(annot)
names={int(r['pc_address'],16):(r['ps2_name'],r['confidence']) for r in csv.DictReader(open(NAME_MAP))}
f=open(original_exe(),'rb').read()
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
WANT={'ret','mov ; ret','mov ; mov ; ret','mov ; jmp','mov ; mov ; jmp','mov ; mov ; mov ; ret','mov ; mov ; mov ; mov ; mov ; ret','xor ; ret','mov ; mov ; mov ; mov ; ret'}
out=[]
for a,t in inv:
    if t or a>=0x519e00 or a in annot or size[a]>32: continue
    real=[]
    for i in md.disasm(f[a-0x400000:a-0x400000+size[a]],a):
        real.append(i)
        if i.mnemonic in('ret','jmp'): break
    sig=' ; '.join(i.mnemonic for i in real)
    if sig not in WANT: continue
    k=bisect.bisect(keys,a); lo=keys[k-1] if k else None; hi=keys[k] if k<len(keys) else None
    nb=annot[lo] if lo and (not hi or a-lo<=hi-a) else annot[hi]
    nbsame=lo and hi and annot[lo]==annot[hi]
    body=' ; '.join((i.mnemonic+' '+i.op_str).strip() for i in real)
    nbytes=sum(i.size for i in real)
    out.append({'addr':'%08x'%a,'sig':sig,'body':body,'bytes':f[a-0x400000:a-0x400000+nbytes].hex(),'neighbor':nb.replace('LEGO Racers 2/src/',''),'between_same_file':bool(nbsame),'ps2':names.get(a)})
json.dump(out,open(OUT,'w'),indent=0)
c=collections.Counter(o['sig'] for o in out); print(len(out),dict(c))
print('with PS2 name',sum(1 for o in out if o['ps2'])),
print('sandwiched between two functions of the same file',sum(o['between_same_file'] for o in out))
for o in out[:12]: print(o['addr'],o['body'],'|',o['neighbor'],o['ps2'])
