import sys,csv,sqlite3,re,os
HERE=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,HERE); from design import *
# the catalog snapshot database is not part of this folder; expected at ref/parts.db next to this script
c=sqlite3.connect(os.path.join(HERE,'ref','parts.db')).cursor()
def nat(r): m=re.match(r'([A-Z]+)(\d+)',r); return (m.group(1),int(m.group(2)))
groups={}
for r,p in PARTS.items():
    k=(p['value'],p['fp'],p['lcsc'],p['mpn'],p['dnp'],p['side']); groups.setdefault(k,[]).append(r)
rows=[];cost=0;ext=set()
for (v,fp,l,m,dnp,side),refs in sorted(groups.items(),key=lambda x:nat(sorted(x[1],key=nat)[0])):
    refs=sorted(refs,key=nat); row=c.execute('select stock,price,lib from p where lcsc=?',(l,)).fetchone() if l else None
    fit='hand-fit / not placed' if dnp else 'JLCPCB places'
    if refs[0] in('U6','U7','U8'): fit='JLCPCB places (pre-order part)'
    if row and not dnp: cost+=row[1]*len(refs); 
    if row and not dnp and row[2]!='base': ext.add(l)
    note=PARTS[refs[0]]['note']
    rows.append([v,' '.join(refs),fp.split(':')[1],l,m,len(refs),'front' if side=='F' else 'back',fit,row[2] or 'extended' if row else '',row[0] if row else '',row[1] if row else '',note])
w=csv.writer(open('out/DipStickVNA-revA-BOM.csv','w',newline=''))
w.writerow(['Comment','Designator','Footprint','LCSC Part #','Manufacturer Part','Qty','Side','Fit','JLCPCB library','JLCPCB stock 2026-12-22','Unit price USD','Notes']); w.writerows(rows)
N=nets()
with open('out/DipStickVNA-revA-netlist.txt','w') as f:
    f.write('DipStick VNA rev A - connection list (net: part.pad ...)\n\n')
    for n in sorted(N):
        if n.startswith('NC_'): continue
        f.write(f'{n}: '+' '.join(f'{r}.{p}' for r,p in sorted(N[n],key=lambda x:nat(x[0])))+'\n')
print('lines',len(rows),'placed parts',sum(1 for p in PARTS.values() if not p['dnp']),'parts cost/board $%.2f'%cost,'extended types',len(ext))
print('mixers+N+encoder+display not in that cost')
# JLCPCB assembly BOM: placed parts only
jw=csv.writer(open('out/DipStickVNA-revA-BOM-JLCPCB.csv','w',newline='')); jw.writerow(['Comment','Designator','Footprint','LCSC Part #'])
n=0
for (v,fp,l,m,dnp,side),refs in sorted(groups.items(),key=lambda x:nat(sorted(x[1],key=nat)[0])):
    if dnp or not l: continue
    jw.writerow([v,','.join(sorted(refs,key=nat)),fp.split(':')[1],l]); n+=len(refs)
print('JLC BOM parts',n)
