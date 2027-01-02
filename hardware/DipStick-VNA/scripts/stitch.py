import pcbnew,math,collections,heapq
mm=pcbnew.FromMM; T=pcbnew.ToMM
W,H=74.0,150.0
LAY=[pcbnew.F_Cu,pcbnew.In1_Cu,pcbnew.In2_Cu,pcbnew.B_Cu]
ROUTE=[pcbnew.F_Cu,pcbnew.In2_Cu,pcbnew.B_Cu]
RF_PAIRS=set()
class G:
    def __init__(s,b):
        s.CL=0.155; s.VCL=0.16; s.b=b; s.gnd=b.FindNet('GND').GetNetCode(); s.CELL=2.0; s.KEEP=[(21.0,105.5,53.0,110.5)]
        s.segs={l:collections.defaultdict(list) for l in LAY}; s.rects={l:collections.defaultdict(list) for l in LAY}; s.holes=collections.defaultdict(list)
        for t in b.GetTracks():
            if t.GetClass()=='PCB_VIA':
                p=(T(t.GetPosition().x),T(t.GetPosition().y)); s.addhole(p,0.15)
                for l in LAY: s.addseg(l,p,p,0.6,t.GetNetCode())
            else: s.addseg(t.GetLayer(),(T(t.GetStart().x),T(t.GetStart().y)),(T(t.GetEnd().x),T(t.GetEnd().y)),T(t.GetWidth()),t.GetNetCode())
        for f in b.GetFootprints():
            for pad in f.Pads():
                bb=pad.GetBoundingBox(); r=(T(bb.GetLeft()),T(bb.GetTop()),T(bb.GetRight()),T(bb.GetBottom()))
                th=pad.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH,pcbnew.PAD_ATTRIB_NPTH)
                if th: s.addhole((T(pad.GetPosition().x),T(pad.GetPosition().y)),max(T(pad.GetDrillSize().x),T(pad.GetDrillSize().y))/2)
                for l in LAY:
                    if th or pad.IsOnLayer(l): s.addrect(l,r,pad.GetNetCode() if pad.GetNetCode()>0 else -1,id(pad))
        zs=list(b.Zones())
        for f in b.GetFootprints(): zs+=list(f.Zones())
        for z in zs:
            if z.GetIsRuleArea():
                bb=z.Outline().BBox(); s.KEEP.append((T(bb.GetLeft())-0.45,T(bb.GetTop())-0.45,T(bb.GetRight())+0.45,T(bb.GetBottom())+0.45))
    def cells(s,x0,y0,x1,y1):
        for i in range(int(x0//s.CELL),int(x1//s.CELL)+1):
            for j in range(int(y0//s.CELL),int(y1//s.CELL)+1): yield (i,j)
    def addseg(s,l,a,c,w,net):
        for k in s.cells(min(a[0],c[0])-1,min(a[1],c[1])-1,max(a[0],c[0])+1,max(a[1],c[1])+1): s.segs[l][k].append((a,c,w,net))
    def addrect(s,l,r,net,tag):
        for k in s.cells(r[0]-1,r[1]-1,r[2]+1,r[3]+1): s.rects[l][k].append((r,net,tag))
    def addhole(s,p,rad):
        for k in s.cells(p[0]-1.6,p[1]-1.6,p[0]+1.6,p[1]+1.6): s.holes[k].append((p,rad))
    @staticmethod
    def dseg(p,a,c):
        vx,vy=c[0]-a[0],c[1]-a[1]; L=vx*vx+vy*vy
        t=0 if L==0 else max(0,min(1,((p[0]-a[0])*vx+(p[1]-a[1])*vy)/L))
        return math.hypot(p[0]-a[0]-t*vx,p[1]-a[1]-t*vy)
    def clear(s,p,rad,l,cl,net,own_pads_block=False,skip=None):
        k=(int(p[0]//s.CELL),int(p[1]//s.CELL))
        for a,c,w,n in s.segs[l].get(k,()):
            if n!=net and s.dseg(p,a,c)<rad+cl+w/2: return False
        for r,n,tag in s.rects[l].get(k,()):
            if tag==skip: continue
            d=math.hypot(max(r[0]-p[0],0,p[0]-r[2]),max(r[1]-p[1],0,p[1]-r[3]))
            if n!=net and d<rad+cl: return False
            if n==net and own_pads_block and d<rad+0.05: return False
        return True
    def inside(s,p,m=0.6):
        if p[0]<m or p[1]<m or p[0]>W-m or p[1]>H-m: return False
        if (p[0]<3.6 or p[0]>W-3.6) and (p[1]<3.6 or p[1]>H-3.6): return False
        return not any(r[0]<p[0]<r[2] and r[1]<p[1]<r[3] for r in s.KEEP)
    def via_ok(s,p,net,skip=None,inpad=False):
        if not s.inside(p,1.0): return False
        for q,rad in s.holes.get((int(p[0]//s.CELL),int(p[1]//s.CELL)),()):
            if math.hypot(p[0]-q[0],p[1]-q[1])<0.15+rad+0.42: return False
        return all(s.clear(p,0.3,l,s.VCL,net,not inpad,skip) for l in LAY)
    def addvia(s,p,net):
        v=pcbnew.PCB_VIA(s.b); v.SetPosition(pcbnew.VECTOR2I(mm(p[0]),mm(p[1]))); v.SetWidth(mm(0.6)); v.SetDrill(mm(0.3)); v.SetViaType(pcbnew.VIATYPE_THROUGH); v.SetLayerPair(pcbnew.F_Cu,pcbnew.B_Cu); v.SetNetCode(net); s.b.Add(v)
        s.addhole(p,0.15)
        for l in LAY: s.addseg(l,p,p,0.6,net)
    def addtrack(s,a,c,l,net,w=0.16):
        t=pcbnew.PCB_TRACK(s.b); t.SetStart(pcbnew.VECTOR2I(mm(a[0]),mm(a[1]))); t.SetEnd(pcbnew.VECTOR2I(mm(c[0]),mm(c[1]))); t.SetWidth(mm(w)); t.SetLayer(l); t.SetNetCode(net); s.b.Add(t); s.addseg(l,a,c,w,net)
    def astar(s,start,l0,net,goal,target=None,w=0.16,limit=400000,layers=ROUTE,allow_via=True,ST=0.2):
        """grid A* from start on layer l0. goal(p,l)->bool. Returns list of (p,l) or None."""
        P=lambda n:(start[0]+n[0]*ST,start[1]+n[1]*ST)
        h=(lambda n: 1.2*math.hypot(P(n)[0]-target[0],P(n)[1]-target[1])/ST) if target else (lambda n:0)
        s0=(0,0,l0); best={s0:0}; prev={}; pq=[(h(s0),0,s0)]; cnt=0
        while pq and cnt<limit:
            f,g,n=heapq.heappop(pq)
            if g>best.get(n,1e9): continue
            cnt+=1; p=P(n)
            if goal(p,n[2]) and n!=s0:
                path=[n]
                while path[-1] in prev: path.append(prev[path[-1]])
                return [(P(q),q[2]) for q in reversed(path)]
            for dx,dy in ((1,0),(-1,0),(0,1),(0,-1),(1,1),(1,-1),(-1,1),(-1,-1)):
                m=(n[0]+dx,n[1]+dy,n[2]); q=P(m)
                if not s.inside(q) or not s.clear(q,w/2,m[2],s.CL,net): continue
                ng=g+(1 if dx==0 or dy==0 else 1.42)
                if ng<best.get(m,1e9): best[m]=ng; prev[m]=n; heapq.heappush(pq,(ng+h(m),ng,m))
            if allow_via and (ST>=0.2 or (n[0]%4==0 and n[1]%4==0)) and s.via_ok(p,net):
                for l in layers:
                    if l==n[2]: continue
                    m=(n[0],n[1],l); ng=g+12*0.2/ST
                    if ng<best.get(m,1e9): best[m]=ng; prev[m]=n; heapq.heappush(pq,(ng+h(m),ng,m))
        return None
    def commit(s,path,net,w=0.16):
        i=0
        while i<len(path)-1:
            p,l=path[i]; j=i+1
            if path[j][1]!=l: s.addvia(p,net); i=j; continue
            d=(round(path[j][0][0]-p[0],3),round(path[j][0][1]-p[1],3))
            while j+1<len(path) and path[j+1][1]==l and (round(path[j+1][0][0]-path[j][0][0],3),round(path[j+1][0][1]-path[j][0][1],3))==d: j+=1
            s.addtrack(p,path[j][0],l,net,w); i=j
def padinfo(pad):
    bb=pad.GetBoundingBox(); r=(T(bb.GetLeft()),T(bb.GetTop()),T(bb.GetRight()),T(bb.GetBottom())); return r,((r[0]+r[2])/2,(r[1]+r[3])/2)
def route_pair(g,b,refA,padA,refB,padB):
    pa=[p for p in b.FindFootprintByReference(refA).Pads() if p.GetNumber()==padA][0]; pb=[p for p in b.FindFootprintByReference(refB).Pads() if p.GetNumber()==padB][0]
    ra,ca=padinfo(pa); rb,cb=padinfo(pb); net=pa.GetNetCode(); la=pcbnew.B_Cu if pa.IsOnLayer(pcbnew.B_Cu) else pcbnew.F_Cu
    thb=pb.GetAttribute()==pcbnew.PAD_ATTRIB_PTH
    goal=lambda p,l: rb[0]<=p[0]<=rb[2] and rb[1]<=p[1]<=rb[3] and (thb or pb.IsOnLayer(l))
    path=g.astar(ca,la,net,goal,target=cb,ST=0.05,limit=1500000)
    if path: g.commit(path,net)
    return bool(path)
def route_to_net(g,b,ref,padn):
    pa=[p for p in b.FindFootprintByReference(ref).Pads() if p.GetNumber()==padn][0]
    ra,ca=padinfo(pa); net=pa.GetNetCode(); la=pcbnew.B_Cu if pa.IsOnLayer(pcbnew.B_Cu) else pcbnew.F_Cu
    def goal(p,l):
        k=(int(p[0]//g.CELL),int(p[1]//g.CELL))
        for a,c,w,n in g.segs[l].get(k,()):
            if n==net and g.dseg(p,a,c)<0.06: return True
        for r,n,tag in g.rects[l].get(k,()):
            if n==net and r!=ra and r[0]<=p[0]<=r[2] and r[1]<=p[1]<=r[3]: return True
        return False
    for w in (0.3,0.2,0.16):
        path=g.astar(ca,la,net,goal,w=w,limit=600000,ST=0.1)
        if path: g.commit(path,net,w); return w
    return False
def stitch(b,pairs=(),fan=True,grid=True,lock=False):
    g=G(b); gnd=g.gnd; print('keepouts',[tuple(round(v,1) for v in k) for k in g.KEEP]); n0=len(list(b.GetTracks()))
    for pr in pairs:
        g.CL=0.215 if pr in RF_PAIRS else 0.155
        print('manual route',pr,route_pair(g,b,*pr) if len(pr)==4 else route_to_net(g,b,*pr))
    g.CL=0.155; g.VCL=0.21
    n_ok=n_fail=n_land=n_maze=0; failed=[]
    for f in b.GetFootprints():
        ref=f.GetReference()
        for pad in f.Pads():
            if pad.GetNetCode()!=gnd or pad.GetAttribute()!=pcbnew.PAD_ATTRIB_SMD: continue
            l=pcbnew.B_Cu if pad.IsOnLayer(pcbnew.B_Cu) else pcbnew.F_Cu
            r,c=padinfo(pad)
            if ref in ('SH1','J1','J2'):
                if not grid: continue
                n=max(1,int(max(r[2]-r[0],r[3]-r[1])//3.0)); horiz=(r[2]-r[0])>(r[3]-r[1])
                for i in range(n+1):
                    p=(r[0]+0.5+(r[2]-r[0]-1.0)*i/max(n,1),c[1]) if horiz else (c[0],r[1]+0.5+(r[3]-r[1]-1.0)*i/max(n,1))
                    if g.via_ok(p,gnd,id(pad),True): g.addvia(p,gnd); n_land+=1
                continue
            if not fan: continue
            half=max(r[2]-r[0],r[3]-r[1])/2; done=False
            for d in [half+0.4+0.12*i for i in range(20)]:
                for ai in range(32):
                    a=ai*math.pi/16; p=(c[0]+d*math.cos(a),c[1]+d*math.sin(a))
                    if not g.via_ok(p,gnd,id(pad)): continue
                    n=int(d/0.1)+1
                    if all(g.clear((c[0]+(p[0]-c[0])*i/n,c[1]+(p[1]-c[1])*i/n),0.1,l,0.155,gnd) for i in range(n+1)):
                        g.addvia(p,gnd); g.addtrack(c,p,l,gnd,0.2); done=True; break
                if done: break
            if not done:
                path=g.astar(c,l,gnd,lambda p,ll: g.via_ok(p,gnd),limit=30000,allow_via=False)
                if path: g.commit(path,gnd); g.addvia(path[-1][0],gnd); done=True; n_maze+=1
            if done: n_ok+=1
            else: n_fail+=1; failed.append(ref+'.'+pad.GetNumber())
    n_grid=0; y=2.0
    while grid and y<H-1.5:
        x=2.0
        while x<W-1.5:
            if g.via_ok((x,y),gnd): g.addvia((x,y),gnd); n_grid+=1
            x+=3.0
        y+=3.0
    print('gnd pad vias',n_ok,'(maze',n_maze,') failed',n_fail,failed,'land vias',n_land,'grid vias',n_grid)
    if lock:
        for t in list(b.GetTracks())[n0:]: t.SetLocked(True)
        for t in b.GetTracks(): t.SetLocked(True)
