# Adds Q104 (P-FET reverse-battery protection) between the battery connector and VBAT on the routed board.
import pcbnew
mm=pcbnew.FromMM; V=lambda x,y: pcbnew.VECTOR2I(mm(x),mm(y))
b=pcbnew.LoadBoard('vna_routed_pre_q104.kicad_pcb')
vbat=b.FindNet('VBAT'); gnd=b.FindNet('GND')
raw=pcbnew.NETINFO_ITEM(b,'BATT_RAW'); b.Add(raw)
f=pcbnew.FOOTPRINT(b.FindFootprintByReference('Q102')); f.SetReference('Q104'); f.SetPosition(V(14.0,133.9)); f.SetOrientationDegrees(270)
for p in f.Pads(): p.SetNet({'1':gnd,'2':vbat,'3':raw}[p.GetNumber()])
b.Add(f)
[p for p in b.FindFootprintByReference('J105').Pads() if p.GetNumber()=='1'][0].SetNet(raw)
def near(a,x,y): return abs(a.x/1e6-x)<0.02 and abs(a.y/1e6-y)<0.02
for t in list(b.GetTracks()):
    if t.GetClass()=='PCB_TRACK' and t.GetNetname()=='VBAT':
        s,e=t.GetStart(),t.GetEnd()
        if (near(s,14,138.15) and near(e,14,133.2)) or (near(s,14,133.2) and near(e,12.38,131.58)) or (near(e,14,133.2) and near(s,12.38,131.58)) or (near(e,14,138.15) and near(s,14,133.2)):
            node=[q for q in (s,e) if abs(q.x/1e6-12.38)<0.02]
            if node: NODE=(node[0].x,node[0].y)
            b.Remove(t)
def tr(net,pts,w=0.3):
    for a,c in zip(pts,pts[1:]):
        t=pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(*a)); t.SetEnd(pcbnew.VECTOR2I(*c)); t.SetWidth(mm(w)); t.SetLayer(pcbnew.B_Cu); t.SetNet(net); b.Add(t)
P=lambda x,y:(mm(x),mm(y))
tr(raw,[P(14,138.15),P(14,134.8375)])
ny=NODE[1]/1e6
tr(vbat,[P(14.95,132.9625),P(14.95,132.3),P(14.55,131.9),P(12.7023,131.9),NODE])
tr(gnd,[P(13.05,132.9625),P(13.05,136.0),P(12.3,136.75),P(12.0,138.15)])
pcbnew.ZONE_FILLER(b).Fill(b.Zones())
pcbnew.SaveBoard('vna_routed.kicad_pcb',b)
print('drc',pcbnew.WriteDRCReport(b,'drc.txt',pcbnew.EDA_UNITS_MILLIMETRES,True))
