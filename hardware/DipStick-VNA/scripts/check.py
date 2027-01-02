import sys,re,os,sqlite3
HERE=os.path.dirname(os.path.abspath(__file__))
FPDIR=os.path.join(HERE,'..','kicad','dipstick.pretty')   # project footprint library
sys.path.insert(0,HERE); from design import *
N=nets(); err=[]
# 1 every net has >=2 pins unless NC_*
for n,p in N.items():
    if n.startswith('NC_'):
        if len(p)!=1: err.append(f'NC net {n} has {len(p)} pins')
    elif len(p)<2: err.append(f'single-pin net {n}: {p}')
# 2 footprints exist and pad sets match exactly
K='/usr/share/kicad/footprints/'
def pads(fp):
    lib,name=fp.split(':'); f=K+lib+'.pretty/'+name+'.kicad_mod'
    if lib=='dipstick': f=os.path.join(FPDIR,name+'.kicad_mod')
    if not os.path.exists(f): return None
    return set(re.findall(r'\(pad "?([^" ]*)"? (?:smd|thru_hole)',open(f).read()))
for r,p in PARTS.items():
    ps=pads(p['fp'])
    if ps is None: err.append(f'{r}: footprint missing {p["fp"]}'); continue
    d=set(p['pins']); 
    ps.discard(""); d.discard("")
    if ps-d: err.append(f'{r}: pads without a net {sorted(ps-d)}')
    if d-ps: err.append(f'{r}: nets on pads that do not exist {sorted(d-ps)}')
# 3 every LCSC number exists in the catalog snapshot and the MPN matches
# (the snapshot database is not part of this folder; expected at ref/parts.db next to this script)
c=sqlite3.connect(os.path.join(HERE,'ref','parts.db')).cursor(); seen={}
for r,p in PARTS.items():
    if not p['lcsc']: continue
    row=c.execute('select mfr,descr,stock,price,lib from p where lcsc=?',(p['lcsc'],)).fetchone()
    if not row: err.append(f'{r}: {p["lcsc"]} not in catalog'); continue
    if row[0].replace(' ','')[:10].upper()!=p['mpn'].replace(' ','')[:10].upper(): err.append(f'{r}: MPN {p["mpn"]} vs catalog {row[0]}')
    seen[p['lcsc']]=row
print('parts',len(PARTS),'nets',len(N),'unique JLC parts',len(seen)); print('\n'.join(err) or 'NO ERRORS')
low=[(l,r[0],r[2]) for l,r in seen.items() if r[2]<3000]; print('low stock:',low)
