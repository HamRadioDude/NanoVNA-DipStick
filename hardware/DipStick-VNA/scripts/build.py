import pcbnew,sys,json,math,os,re
HERE=os.path.dirname(os.path.abspath(__file__))
FPDIR=os.path.join(HERE,'..','kicad','dipstick.pretty')   # project footprint library
sys.path.insert(0,HERE); from design import *
mm=pcbnew.FromMM; V=lambda x,y: pcbnew.VECTOR2I(mm(x),mm(y))
W,H=74.0,150.0
K='/usr/share/kicad/footprints/'
PARTS['SH1']=dict(value='shield frame land',fp='dipstick:SHIELD_FRAME',lcsc='',mpn='',pins={'1':'GND'},note='Solder land for a 60 x 41.8 mm RF shield frame and lid. No part chosen yet.',dnp=True,side='B')
for i,(x,y) in enumerate([(3.5,3.5),(70.5,3.5),(3.5,146.5),(70.5,146.5)]):
    PARTS['H%d'%(i+1)]=dict(value='M2.5 hole',fp='MountingHole:MountingHole_2.7mm_M2.5',lcsc='',mpn='',pins={},note='',dnp=True,side='F')
b=pcbnew.BOARD(); b.SetCopperLayerCount(4)
ds=b.GetDesignSettings(); ds.m_TrackMinWidth=mm(0.127); ds.m_MinClearance=mm(0.127); ds.m_ViasMinSize=mm(0.45); ds.m_MinThroughDrill=mm(0.2); ds.m_CopperEdgeClearance=mm(0.3)
ds.SetBoardThickness(mm(1.6))
netobj={}
def net(n):
    if n not in netobj: ni=pcbnew.NETINFO_ITEM(b,n); b.Add(ni); netobj[n]=ni
    return netobj[n]
FP={}
for ref,p in PARTS.items():
    lib,name=p['fp'].split(':'); path=FPDIR if lib=='dipstick' else K+lib+'.pretty'
    f=pcbnew.FootprintLoad(path,name); assert f,ref
    f.SetReference(ref); f.SetValue(p['value']); b.Add(f)
    for pad in f.Pads():
        n=p['pins'].get(pad.GetNumber())
        if n and not n.startswith('NC_'): pad.SetNet(net(n))
    if p['dnp']: f.SetAttributes(f.GetAttributes()|pcbnew.FP_EXCLUDE_FROM_POS_FILES)
    f.Value().SetVisible(False)
    FP[ref]=f
def put(ref,x,y,rot=0):
    f=FP[ref]; f.SetPosition(V(x,y))
    if PARTS[ref]['side']=='B' and not f.IsFlipped(): f.Flip(V(x,y),ref not in ('J1','J2','SH1'))
    f.SetOrientationDegrees(rot)
def bbox(ref):
    f=FP[ref]; xs=[];ys=[]
    for pad in f.Pads():
        r=pad.GetBoundingBox(); xs+=[r.GetLeft(),r.GetRight()]; ys+=[r.GetTop(),r.GetBottom()]
    for g in f.GraphicalItems():
        if g.GetLayer() in (pcbnew.F_CrtYd,pcbnew.B_CrtYd) and g.GetClass()!='FP_TEXT':
            r=g.GetBoundingBox(); xs+=[r.GetLeft(),r.GetRight()]; ys+=[r.GetTop(),r.GetBottom()]
    T=pcbnew.ToMM
    return (T(min(xs)),T(min(ys)),T(max(xs)),T(max(ys))) if xs else (T(f.GetPosition().x)-2.2,T(f.GetPosition().y)-2.2,T(f.GetPosition().x)+2.2,T(f.GetPosition().y)+2.2)
def fabext(ref):
    f=FP[ref]; xs=[];ys=[]
    for g in f.GraphicalItems():
        if g.GetLayer() in (pcbnew.F_Fab,pcbnew.B_Fab) and g.GetClass()!='FP_TEXT':
            r=g.GetBoundingBox(); xs+=[r.GetLeft(),r.GetRight()]; ys+=[r.GetTop(),r.GetBottom()]
    T=pcbnew.ToMM; return (T(min(xs)),T(min(ys)),T(max(xs)),T(max(ys)))
def orient(ref,x,y,dx,dy,pads=None):
    """rotate so the centroid of the (numbered) pads lies in direction (dx,dy) from the body centre"""
    best=None
    for rot in (0,90,180,270):
        put(ref,x,y,rot); f=FP[ref]; fe=fabext(ref); cx=(fe[0]+fe[2])/2; cy=(fe[1]+fe[3])/2
        ps=[q for q in f.Pads() if (q.GetNumber() in pads if pads else q.GetNumber()!='')]
        px=sum(pcbnew.ToMM(q.GetPosition().x) for q in ps)/len(ps); py=sum(pcbnew.ToMM(q.GetPosition().y) for q in ps)/len(ps)
        s=(px-cx)*dx+(py-cy)*dy
        if best is None or s>best[0]: best=(s,rot)
    put(ref,x,y,best[1]); return best[1]
def shift_edge(ref,edge):
    fe=fabext(ref); f=FP[ref]; p=f.GetPosition()
    if edge=='bottom': f.Move(V(0,H-fe[3]))
    if edge=='left': f.Move(V(0-fe[0],0))
    if edge=='right': f.Move(V(W-fe[2],0))
occ={'F':[],'B':[]}
TH={'ENC1','J101','J106','H1','H2','H3','H4'}
placed=set()
def claim(ref,extra=0.0):
    x0,y0,x1,y1=bbox(ref); r=(x0-extra,y0-extra,x1+extra,y1+extra)
    sides='FB' if ref in TH else PARTS[ref]['side']
    for s in sides: occ[s].append(r)
    placed.add(ref)
def free(r,side):
    if r[0]<1.2 or r[1]<1.2 or r[2]>W-1.2 or r[3]>H-1.2: return False
    for o in occ[side]:
        if r[0]<o[2] and r[2]>o[0] and r[1]<o[3] and r[3]>o[1]: return False
    return True
# ---------------- fixed placement
put('J1',23,0,180); put('J2',51,0,180); put('SH1',67,6.7,180)
for r in ('J1','J2'): claim(r)
for x0,y0,x1,y1 in [(7,6.7,20.5,7.7),(25.5,6.7,48.5,7.7),(53.5,6.7,67,7.7),(7,47.5,67,48.5),(7,6.7,8,48.5),(66,6.7,67,48.5)]: occ['B'].append((x0-.3,y0-.3,x1+.3,y1+.3))
placed.add('SH1')
occ['B'].append((21,106,53,110)); occ['F'].append((21,105,53,110))        # flex slot
for i,r in enumerate(['H1','H2','H3','H4']): put(r,*[(3.5,3.5),(70.5,3.5),(3.5,146.5),(70.5,146.5)][i]); claim(r)
fixed=[('C55',23,9.6,270),('C56',51,9.6,270),('Y1',37,11.6,0),('U5',37,17.5,0),('U7',23,29,0),('U6',37,29,0),('U8',51,29,0),('U9',37,41.2,0),
       ('U4',37,67,0),('U102',18,58,0),('U103',12,122,0),('SW101',10,96,0),('SW102',10,104,0),
       ('SW4',19,117,0),('SW2',37,117,0),('SW5',55,117,0),('SW1',13,133,0),('SW3',61,133,0),('LED1',64,110.5,0),('LED2',68.5,110.5,0),
       ('J101',70,52,0),('J106',70,134.5,0)]
for r,x,y,rot in fixed: put(r,x,y,rot); claim(r,1.3 if r in ('U4','U9','U5','U103') else (0.6 if r in ('U6','U7','U8','U102') else 0.0))
orient('J104',37,146,0,-1); shift_edge('J104','bottom'); claim('J104',0.2)
orient('J103',8,78,1,0,pads=['1','2','3','4','5','6','7','8']); shift_edge('J103','left'); claim('J103')
orient('SW6',70,113,-1,0,pads=['1','2','3']); shift_edge('SW6','right'); claim('SW6')
orient('U106',60,93,-1,0,pads=[str(i) for i in range(1,19)]); FP['U106'].Move(V(W-fabext('U106')[2],0)); claim('U106')
orient('J102',37,101,0,-1,pads=[str(i) for i in range(1,41)]); claim('J102',0.6)
orient('J105',13,141,0,-1,pads=['1','2']); claim('J105')
put('ENC1',29.5,129.5,0); claim('ENC1')
for i in range(18):
    r='TP%d'%(i+1); put(r,20+4*(i%9),111.6+3.0*(i//9)); claim(r)
# ---------------- automatic placement of everything else (back side)
hints={}
def H_(refs,x,y):
    for r in refs.split(): hints[r]=(x,y)
H_('C101 C102 C103 C104 C105 L101 C106 C107 C108 R6 R7 R8 R101 R102 R47 R103 R104 R3',37,67)
H_('C43',37,25); H_('C44',23,25); H_('C48',51,25)
H_('C117 C118 C119 C120 R120 R118',12,122); H_('U3 U10 C3 C61 C62 C63 C40 C4',56,53); H_('U11 C53 C2',54,80); H_('U105 C124 C125 C126 R128',46,91)
H_('U101 C113 R111 R109',17,88); H_('C114 R112',18,58); H_('C54 U15',52,103); H_('U104 C121 C122',26,78)
for r,x,y in [('D101',21.2,12.0),('R10',25.2,12.6),('R9',23,14.2),('R11',25.2,15.8),('R12',21,15.8),('R14',28.4,14.4),('R19',19.2,13.6),('R20',17.6,15.6),('C16',19.6,20),('R18',23,17.6),('R21',25,19),('C15',23,21),
 ('R16',31,15.5),('R17',31.5,19),('C13',34,22.5),('C14',36,22.5),('C12',41.2,16.0),('C11',41.2,19.8),('R107',25,124),('R108',25,136),('C109',25,126),('C110',25,138),('R26',41,22.5),('C19',41,24.5),('R27',29,24),('C20',27.5,26),('R28',45,24),('C21',46.5,26),
 ('D102',49.2,12),('R24',53,12.2),('R22',51,14),('R23',53.4,15.6),('R25',51.5,16.8),('C17',50.4,20),('C18',52.6,20),('R40',33.4,10.4),('C46',33.4,12.2)]: hints[r]=(x,y)
N=nets()
def padpos(ref,pad):
    for q in FP[ref].Pads():
        if q.GetNumber()==pad: return pcbnew.ToMM(q.GetPosition().x),pcbnew.ToMM(q.GetPosition().y)
def target(ref):
    if ref in hints: return hints[ref],99
    sx=sy=sw=0; links=0
    for pad,n in PARTS[ref]['pins'].items():
        if n=='GND' or n.startswith('NC_'): continue
        others=[(r,p) for r,p in N[n] if r!=ref and r in placed]
        if not others or len(N[n])>14: continue
        w=1.0/len(N[n])
        for r,p in others:
            pp=padpos(r,p); sx+=pp[0]*w; sy+=pp[1]*w; sw+=w; links+=1
    return ((sx/sw,sy/sw),links) if sw else (None,0)
todo=[r for r in PARTS if r not in placed]
while todo:
    scored=sorted(((target(r)[1],r) for r in todo),reverse=True)
    links,ref=scored[0]
    t=target(ref)[0] or (37,90)
    done=False
    for rad in [i*0.4 for i in range(0,120)]:
        npts=max(1,int(2*math.pi*rad/0.4))
        for k in range(npts):
            a=2*math.pi*k/npts; x=round((t[0]+rad*math.cos(a))/0.2)*0.2; y=round((t[1]+rad*math.sin(a))/0.2)*0.2
            for rot in (0,90):
                put(ref,x,y,rot); bb=bbox(ref); r=(bb[0]-0.3,bb[1]-0.3,bb[2]+0.3,bb[3]+0.3)
                if free(r,'B'): done=True; break
            if done: break
        if done: break
    assert done,ref
    claim(ref,0.3); todo.remove(ref)
# ---------------- outline, slot, zones
def line(x0,y0,x1,y1):
    s=pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetStart(V(x0,y0)); s.SetEnd(V(x1,y1)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); b.Add(s)
def arc(cx,cy,a0):
    s=pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_ARC); R=RR
    p=lambda a:(cx+R*math.cos(math.radians(a)),cy+R*math.sin(math.radians(a)))
    s.SetArcGeometry(V(*p(a0)),V(*p(a0+45)),V(*p(a0+90))); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); b.Add(s)
def rrect(x0,y0,x1,y1,r):
    global RR; RR=r
    line(x0+r,y0,x1-r,y0); line(x1,y0+r,x1,y1-r); line(x1-r,y1,x0+r,y1); line(x0,y1-r,x0,y0+r)
    arc(x0+r,y0+r,180); arc(x1-r,y0+r,270); arc(x1-r,y1-r,0); arc(x0+r,y1-r,90)
rrect(0,0,W,H,3.0); rrect(22,106.5,52,109.5,1.0)
def zone(layer,netname):
    z=pcbnew.ZONE(b); z.SetLayer(layer); z.SetNet(net(netname)); o=z.Outline(); o.NewOutline()
    for x,y in [(0,0),(W,0),(W,H),(0,H)]: o.Append(mm(x),mm(y))
    z.SetLocalClearance(mm(0.2)); z.SetMinThickness(mm(0.2)); z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL); z.SetThermalReliefGap(mm(0.25)); z.SetThermalReliefSpokeWidth(mm(0.3)); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    b.Add(z); return z
zone(pcbnew.In1_Cu,'GND')
# antenna keep-out for the ESP32 module (all copper layers)
fe=fabext('U106'); kz=pcbnew.ZONE(b); kz.SetIsRuleArea(True); kz.SetDoNotAllowCopperPour(True); kz.SetDoNotAllowTracks(True); kz.SetDoNotAllowVias(True); kz.SetDoNotAllowPads(False); kz.SetDoNotAllowFootprints(False)
ls=pcbnew.LSET(); [ls.AddLayer(l) for l in (pcbnew.F_Cu,pcbnew.In1_Cu,pcbnew.In2_Cu,pcbnew.B_Cu)]; kz.SetLayerSet(ls)
o=kz.Outline(); o.NewOutline(); ax0=fe[2]-6.3
for x,y in [(ax0,fe[1]-1),(W,fe[1]-1),(W,fe[3]+1),(ax0,fe[3]+1)]: o.Append(mm(x),mm(y))
b.Add(kz)
kz=pcbnew.ZONE(b); kz.SetIsRuleArea(True); kz.SetDoNotAllowCopperPour(True); kz.SetDoNotAllowTracks(True); kz.SetDoNotAllowVias(True); kz.SetDoNotAllowPads(False); kz.SetDoNotAllowFootprints(False); kz.SetLayerSet(ls)
o=kz.Outline(); o.NewOutline()
for x,y in [(21.4,105.9),(52.6,105.9),(52.6,110.1),(21.4,110.1)]: o.Append(mm(x),mm(y))
b.Add(kz)
for f in FP.values():
    f.Reference().SetTextSize(pcbnew.VECTOR2I(mm(0.8),mm(0.8))); f.Reference().SetTextThickness(mm(0.12)); f.SetLocalClearance(0)
    for pad in f.Pads(): pad.SetLocalClearance(0)
    if re.match(r'(R|C|L|D|Q|TP|H)\d',f.GetReference()): f.Reference().SetLayer(pcbnew.B_Fab if f.IsFlipped() else pcbnew.F_Fab)
b.Save('vna.kicad_pcb')
pro={"board":{"design_settings":{"rules":{"min_clearance":0.127,"min_track_width":0.127,"min_via_diameter":0.45,"min_through_hole_diameter":0.2,"min_copper_edge_clearance":0.3,"min_hole_clearance":0.25,"min_hole_to_hole":0.25,"min_via_annular_width":0.1,"min_silk_clearance":0.0}}},
 "net_settings":{"classes":[
  {"name":"Default","clearance":0.15,"track_width":0.16,"via_diameter":0.6,"via_drill":0.3,"microvia_diameter":0.3,"microvia_drill":0.1,"diff_pair_width":0.2,"diff_pair_gap":0.25,"diff_pair_via_gap":0.25,"bus_width":12,"wire_width":6,"line_style":0,"pcb_color":"rgba(0,0,0,0)","schematic_color":"rgba(0,0,0,0)"},
  {"name":"RF","clearance":0.2,"track_width":0.35,"via_diameter":0.6,"via_drill":0.3,"microvia_diameter":0.3,"microvia_drill":0.1,"diff_pair_width":0.2,"diff_pair_gap":0.25,"diff_pair_via_gap":0.25,"bus_width":12,"wire_width":6,"line_style":0,"pcb_color":"rgba(0,0,0,0)","schematic_color":"rgba(0,0,0,0)"},
  {"name":"PWR","clearance":0.15,"track_width":0.3,"via_diameter":0.6,"via_drill":0.3,"microvia_diameter":0.3,"microvia_drill":0.1,"diff_pair_width":0.2,"diff_pair_gap":0.25,"diff_pair_via_gap":0.25,"bus_width":12,"wire_width":6,"line_style":0,"pcb_color":"rgba(0,0,0,0)","schematic_color":"rgba(0,0,0,0)"}],
 "netclass_patterns":[{"netclass":"RF","pattern":n} for n in ['PORT1','PORT2','BR_A','BR_B','RF_SRC','THR_IN']]+[{"netclass":"PWR","pattern":n} for n in ['VBUS','VSYS','VBAT','VCC','VDD','+5V','AVDD','ESP_3V3','VDDA','VSD','VCODEC','V5351','VMIX_REF','VMIX_RFL','VMIX_THR','BL_K','BL_SNS','CP_P','CP_N']],
 "meta":{"version":3}},"meta":{"filename":"vna.kicad_pro","version":1}}
json.dump(pro,open('vna.kicad_pro','w'),indent=1)
print('placed',len(placed),'of',len(PARTS))
