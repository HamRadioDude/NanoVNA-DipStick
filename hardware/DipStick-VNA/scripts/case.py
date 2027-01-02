# DipStick VNA rev A case, first draft. Units mm.
# Coordinates: X = board x (0..74), Y = 150 - board y (N jacks at Y=150), Z = 0 at the PCB front (screen) face, +Z toward the user.
import cadquery as cq

BW, BH, PCB_T = 74.0, 150.0, 1.6
CL, WALL = 0.5, 2.5              # board-to-wall clearance, wall thickness
ZF, ZFI = 9.0, 7.0               # front outer / inner face
ZSPLIT = -0.8                    # shells meet on the N-jack axis (middle of the PCB)
COMP = 5.0                       # room for parts under the board
BATT = (50.0, 60.0, 8.0)         # LP805060 cell
ZBI = -PCB_T - COMP - BATT[2] - 0.6   # back inner face
ZB = ZBI - 2.2                   # back outer face
R_OUT = 6.0
# ---- ASSUMED part sizes: confirm with the real parts before moulding ----
LCD_W, LCD_H, LCD_T = 61.0, 96.0, 3.8      # 4.0" ST7796 module with touch (measure the panel in hand)
LCD_Y0 = 8.0                               # board y of the module's top edge
ACT_W, ACT_H, ACT_SHIFT = 56.5, 84.5, 2.5  # visible window, and its shift toward the top of the module
N_BORE = 16.4                              # N jack barrel clearance (choose the jack, then set this)
def Y(y): return BH - y

HOLES = [(3.5, 3.5), (70.5, 3.5), (3.5, 146.5), (70.5, 146.5)]
KEYS = [(19, 117), (37, 117), (55, 117), (13, 133), (61, 133)]
ENC = (37.0, 132.0)
LEDS = [(64, 110.5), (68.5, 110.5)]
NJ = [23.0, 51.0]

x0, x1, y0, y1 = -CL - WALL, BW + CL + WALL, -CL - WALL, BH + CL + WALL
cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
OW, OH = x1 - x0, y1 - y0
IW, IH, R_IN = OW - 2 * WALL, OH - 2 * WALL, R_OUT - WALL

def plan(w, h, r, z, height):
    return (cq.Workplane('XY').workplane(offset=z).center(cx, cy).rect(w, h).extrude(height).edges('|Z').fillet(r))

# ---------------- front shell ----------------
front = plan(OW, OH, R_OUT, ZSPLIT, ZF - ZSPLIT).faces('>Z').edges().fillet(2.5)
front = front.cut(plan(IW, IH, R_IN, ZSPLIT, ZFI - ZSPLIT))
# screen frame: fills the gap between the front wall and the LCD glass, then the hooded window is cut through it
lcx, lcy = BW / 2, Y(LCD_Y0 + LCD_H / 2)
frame = cq.Workplane('XY').workplane(offset=LCD_T + 0.1).center(lcx, lcy).rect(LCD_W + 4, LCD_H + 4).extrude(ZFI - LCD_T - 0.1 + 0.5)
front = front.union(frame)
win = (cq.Workplane('XY').workplane(offset=LCD_T).center(lcx, lcy + ACT_SHIFT).rect(ACT_W, ACT_H)
       .extrude(ZF - LCD_T + 0.01, taper=-35))
front = front.cut(win)
# screw bosses (thread-forming M2.5 or heat-set insert), resting on the PCB
for hx, hy in HOLES:
    b = cq.Workplane('XY').center(hx, Y(hy)).circle(3.25).extrude(ZFI + 0.5)
    front = front.union(b).cut(cq.Workplane('XY').center(hx, Y(hy)).circle(1.05).extrude(6.0))
for kx, ky in KEYS:
    front = front.cut(cq.Workplane('XY').workplane(offset=ZFI - 1).center(kx, Y(ky)).circle(4.1).extrude(4))
front = front.cut(cq.Workplane('XY').workplane(offset=ZFI - 1).center(ENC[0], Y(ENC[1])).circle(3.7).extrude(4))
for lx, ly in LEDS:
    front = front.cut(cq.Workplane('XY').workplane(offset=ZFI - 1).center(lx, Y(ly)).circle(1.0).extrude(4))
# groove for the back shell's tongue
groove = plan(IW + 2.5, IH + 2.5, R_IN + 1.25, ZSPLIT, 1.3).cut(plan(IW, IH, R_IN, ZSPLIT, 1.3))
front = front.cut(groove)

# ---------------- back shell ----------------
back = plan(OW, OH, R_OUT, ZB, ZSPLIT - ZB).faces('<Z').edges().fillet(5.0)
back = back.cut(plan(IW, IH, R_IN, ZBI, ZSPLIT - ZBI))
tongue = plan(IW + 2.2, IH + 2.2, R_IN + 1.1, ZSPLIT, 1.1).cut(plan(IW + 0.2, IH + 0.2, R_IN + 0.1, ZSPLIT, 1.1))
back = back.union(tongue)
for hx, hy in HOLES:
    b = cq.Workplane('XY').workplane(offset=ZBI - 0.5).center(hx, Y(hy)).circle(4.0).extrude(-PCB_T - ZBI + 0.5)
    back = back.union(b)
for hx, hy in HOLES:
    back = back.cut(cq.Workplane('XY').workplane(offset=ZB - 1).center(hx, Y(hy)).circle(1.45).extrude(30))
    back = back.cut(cq.Workplane('XY').workplane(offset=ZB - 1).center(hx, Y(hy)).circle(2.6).extrude(-8.0 - ZB + 1))
# battery cradle ribs
bcx, bcy = BW / 2, Y(45.0)
for dx, dy, w, h in [(-BATT[0] / 2 - 1.3, 0, 1.6, 30), (BATT[0] / 2 + 1.3, 0, 1.6, 30), (0, BATT[1] / 2 + 1.3, 30, 1.6), (0, -BATT[1] / 2 - 1.3, 30, 1.6)]:
    back = back.union(cq.Workplane('XY').workplane(offset=ZBI - 0.5).center(bcx + dx, bcy + dy).rect(w, h).extrude(6.5))
# openings: USB-C (bottom end), microSD (left side), power slide switch (right side), BOOT/RESET pin holes (back)
back = back.cut(cq.Workplane('XY').box(10.0, 12, 4.2, centered=True).translate((37.0, y0, -PCB_T - 1.6)))
back = back.cut(cq.Workplane('XY').box(13.0, 2.4, 7.4, centered=True).translate((37.0, y0, -PCB_T - 1.6)))
back = back.cut(cq.Workplane('XY').box(12, 13.0, 2.6, centered=True).translate((x0, Y(78.0), -PCB_T - 1.2)))
back = back.cut(cq.Workplane('XY').box(12, 8.0, 2.4, centered=True).translate((x1, Y(113.0), -PCB_T - 0.8)))
for px, py in [(10, 96), (10, 104)]:
    back = back.cut(cq.Workplane('XY').workplane(offset=ZB - 1).center(px, Y(py)).circle(1.1).extrude(5))
# N jack bores through the top end wall, half in each shell
for nx in NJ:
    bore = cq.Workplane('XZ').workplane(offset=-(y1 + 1)).center(nx, ZSPLIT).circle(N_BORE / 2).extrude(WALL + 2.5)
    front = front.cut(bore); back = back.cut(bore)

# ---------------- key cap (print 5) ----------------
cap = (cq.Workplane('XY').workplane(offset=1.7).circle(3.9).extrude(ZF + 1.0 - 1.7)
       .union(cq.Workplane('XY').workplane(offset=ZFI - 1.2).circle(5.3).extrude(1.0))
       .faces('>Z').edges().fillet(0.8))

# ---------------- reference solids (not for printing) ----------------
pcb = cq.Workplane('XY').workplane(offset=-PCB_T).center(BW / 2, BH / 2).rect(BW, BH).extrude(PCB_T).edges('|Z').fillet(3.0)
for hx, hy in HOLES:
    pcb = pcb.cut(cq.Workplane('XY').workplane(offset=-PCB_T - 1).center(hx, Y(hy)).circle(1.35).extrude(4))
lcd = cq.Workplane('XY').center(lcx, lcy).rect(LCD_W, LCD_H).extrude(LCD_T)
batt = cq.Workplane('XY').workplane(offset=ZBI).center(bcx, bcy).rect(BATT[0], BATT[1]).extrude(BATT[2])

if __name__ == '__main__':
    import os
    os.makedirs('out/case', exist_ok=True)
    parts = {'front-shell': front, 'back-shell': back, 'key-cap': cap}
    for n, s in parts.items():
        cq.exporters.export(s, f'out/case/DipStickVNA-case-{n}.step')
        cq.exporters.export(s, f'out/case/DipStickVNA-case-{n}.stl', tolerance=0.05, angularTolerance=0.2)
    asm = cq.Assembly()
    asm.add(front, name='front', color=cq.Color(0.16, 0.17, 0.19))
    asm.add(back, name='back', color=cq.Color(0.95, 0.45, 0.1))
    asm.add(pcb, name='pcb', color=cq.Color(0.1, 0.4, 0.2)); asm.add(lcd, name='lcd', color=cq.Color(0.05, 0.05, 0.08))
    asm.add(batt, name='battery', color=cq.Color(0.6, 0.6, 0.65))
    for i, (kx, ky) in enumerate(KEYS):
        asm.add(cap.translate((kx, Y(ky), 0)), name=f'cap{i}', color=cq.Color(0.95, 0.45, 0.1))
    asm.save('out/case/DipStickVNA-case-assembly.step')
    vol = lambda s: s.val().Volume()
    print('outer size %.1f x %.1f x %.1f mm' % (OW, OH, ZF - ZB))
    for n, s in parts.items(): print(n, 'volume %.1f cm3' % (vol(s) / 1000), 'solids', s.solids().size())
    for a, b in [('front', 'back'), ('front', 'pcb'), ('back', 'pcb'), ('front', 'lcd'), ('back', 'batt'), ('front', 'batt')]:
        d = dict(front=front, back=back, pcb=pcb, lcd=lcd, batt=batt)
        try: v = vol(d[a].intersect(d[b]))
        except Exception: v = 0.0
        print('overlap', a, b, '%.2f mm3' % v)
    capsall = [cap.translate((kx, Y(ky), 0)) for kx, ky in KEYS]
    print('overlap caps/front %.2f mm3' % sum(vol(c.intersect(front)) if c.intersect(front).solids().size() else 0 for c in capsall))
