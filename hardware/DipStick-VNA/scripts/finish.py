import pcbnew,re,sys
mm=pcbnew.FromMM; OUT=sys.argv[3] if len(sys.argv)>3 else 'vna_routed.kicad_pcb'
b=pcbnew.LoadBoard(sys.argv[2] if len(sys.argv)>2 else 'vna_fan.kicad_pcb')

def parse(t):
    tok=re.findall(r'"[^"]*"|\(|\)|[^\s()]+',t); st=[[]]
    for k in tok:
        if k=='(': st.append([])
        elif k==')': x=st.pop(); st[-1].append(x)
        else: st[-1].append(k.strip('"'))
    return st[0][0]
ses=parse(open(sys.argv[1] if len(sys.argv)>1 else 'vna.ses').read()); S=10000.0
routes=[x for x in ses if isinstance(x,list) and x[0]=='routes'][0]
nw=nv=0
for net in [x for x in routes if isinstance(x,list) and x[0]=='network_out'][0][1:]:
    ni=b.FindNet(net[1]); assert ni,net[1]
    for it in net[2:]:
        if it[0]=='wire':
            p=it[1]; layer=b.GetLayerID(p[1]); w=int(p[2]); pts=[(float(p[i])/S,-float(p[i+1])/S) for i in range(3,len(p),2)]
            for a,c in zip(pts,pts[1:]):
                t=pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(mm(a[0]),mm(a[1]))); t.SetEnd(pcbnew.VECTOR2I(mm(c[0]),mm(c[1]))); t.SetWidth(mm(w/S)); t.SetLayer(layer); t.SetNet(ni); b.Add(t); nw+=1
        elif it[0]=='via':
            v=pcbnew.PCB_VIA(b); v.SetPosition(pcbnew.VECTOR2I(mm(float(it[2])/S),mm(-float(it[3])/S))); v.SetWidth(mm(0.6)); v.SetDrill(mm(0.3)); v.SetViaType(pcbnew.VIATYPE_THROUGH); v.SetLayerPair(pcbnew.F_Cu,pcbnew.B_Cu); v.SetNet(ni); b.Add(v); nv+=1
print('imported',nw,nv)
import sys; SRC=sys.argv[1] if len(sys.argv)>1 else 'vna.ses'
from stitch import stitch
seen=set(); dup=0
for t in list(b.GetTracks()):
    k=(t.GetClass(),t.GetLayer(),t.GetNetCode(),)+tuple(sorted([(t.GetStart().x,t.GetStart().y),(t.GetEnd().x,t.GetEnd().y)]))
    if k in seen: b.Remove(t); dup+=1
    seen.add(k)
print('duplicates removed',dup)
for r in ('TP17','TP18'):
    fp_=b.FindFootprintByReference(r)
    if fp_: b.Remove(fp_)
for t in list(b.GetTracks()):
    if t.GetNetname() in ('CODEC_RST','CODEC_DVDD','RF_SRC','LO_BUS'): b.Remove(t); continue
    if t.GetNetname()=='GND':
        for q in ([t.GetPosition()] if t.GetClass()=='PCB_VIA' else [t.GetStart(),t.GetEnd()]):
            if abs(pcbnew.ToMM(q.x)-37.25)<0.05 and abs(pcbnew.ToMM(q.y)-44.48)<0.1: b.Remove(t); break
for x,n in ((35.75,'CODEC_RST'),(36.25,'VCODEC'),(36.75,'CODEC_DVDD')):
    t=pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(mm(x),mm(43.6375))); t.SetEnd(pcbnew.VECTOR2I(mm(x),mm(44.7))); t.SetWidth(mm(0.16)); t.SetLayer(pcbnew.B_Cu); t.SetNet(b.FindNet(n)); b.Add(t)
b.BuildConnectivity(); PAIRS=[('U9','30','U9','26'),('U9','31','R38','2'),('U9','29','C35','1'),('U9','6','U9','26'),('C38','1'),('R4','1'),('R121','1'),('U9','28')]
import os
K={'a':('U9','30','U9','26'),'b':('U9','31','R38','2'),'c':('U9','29','C35','1'),'d':('C35','1','U9','29')}
if os.environ.get('ORDER'): PAIRS=[K[ch] for ch in os.environ['ORDER']]+PAIRS[3:]
RFP=[('R10','1','R11','1'),('R14','1'),('R16','1'),('C12','2'),('R26','1','C11','2'),('R27','1'),('R28','1')]
PAIRS=PAIRS[:3]+RFP+PAIRS[3:]
import stitch as _st; _st.RF_PAIRS=set(RFP)
if os.environ.get('QUICK'):
    stitch(b,PAIRS[:10],fan=False,grid=False)
    for n in ('RF_SRC','LO_BUS'): print(n,round(sum(t.GetLength() for t in b.GetTracks() if t.GetClass()=='PCB_TRACK' and t.GetNetname()==n)/1e6,1),{b.GetLayerName(t.GetLayer()) for t in b.GetTracks() if t.GetNetname()==n and t.GetClass()=='PCB_TRACK'},sum(1 for t in b.GetTracks() if t.GetNetname()==n and t.GetClass()=='PCB_VIA'))
    sys.exit()
stitch(b,PAIRS,fan=False,grid=True)
W,H=74.0,150.0
def zone(layer):
    z=pcbnew.ZONE(b); z.SetLayer(layer); z.SetNet(b.FindNet('GND')); o=z.Outline(); o.NewOutline()
    for x,y in [(0,0),(W,0),(W,H),(0,H)]: o.Append(mm(x),mm(y))
    z.SetLocalClearance(mm(0.25)); z.SetMinThickness(mm(0.2)); z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL); z.SetThermalReliefGap(mm(0.25)); z.SetThermalReliefSpokeWidth(mm(0.3)); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS); z.SetAssignedPriority(0)
    b.Add(z)
for l in (pcbnew.F_Cu,pcbnew.In2_Cu,pcbnew.B_Cu): zone(l)
pcbnew.ZONE_FILLER(b).Fill(b.Zones())
b.BuildConnectivity()
print('tracks',len([t for t in b.GetTracks() if t.GetClass()=='PCB_TRACK']),'vias',len([t for t in b.GetTracks() if t.GetClass()=='PCB_VIA']))
print('unconnected',b.GetConnectivity().GetUnconnectedCount(False))
b.Save(OUT)
import shutil; shutil.copy('vna.kicad_pro','vna_routed.kicad_pro')
b=pcbnew.LoadBoard(OUT)
print('drc',pcbnew.WriteDRCReport(b,'drc.txt',pcbnew.EDA_UNITS_MILLIMETRES,True))
