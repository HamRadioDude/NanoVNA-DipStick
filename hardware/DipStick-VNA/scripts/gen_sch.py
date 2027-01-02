import sys,uuid,re,math,os
HERE=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,HERE); from design import *
U=lambda: str(uuid.uuid4()); ROOT=U()
def esc(s): return s.replace('\\','\\\\').replace('"','\\"')
def nat(k): return [int(t) if t.isdigit() else t for t in re.split(r'(\d+)',k)]
libs=[];inst=[];x=40.64;y=30.48;COLW=68.58;YMAX=780
F='(effects (font (size 1.27 1.27)))'
for ref,p in PARTS.items():
    pins=sorted((k for k in p['pins'] if k!=''),key=nat); n=len(pins)
    if n==0: continue
    left=pins[:(n+1)//2]; right=pins[(n+1)//2:]; rows=max(len(left),len(right)); h=rows*2.54+2.54; w=10.16
    if y+h+12>YMAX: y=30.48; x+=COLW
    cy=round((y+h/2+5.08)/2.54)*2.54
    pl=[]; sheet=[]
    for side,lst in (('L',left),('R',right)):
        for i,num in enumerate(lst):
            py=(rows-1)*1.27-i*2.54; px=-w/2-2.54 if side=='L' else w/2+2.54
            pl.append(f'(pin passive line (at {px:.2f} {py:.2f} {0 if side=="L" else 180}) (length 2.54) (name "~" {F}) (number "{esc(num)}" {F}))')
            sx=x+px; sy=cy-py; netn=p['pins'][num]
            if netn.startswith('NC_'): sheet.append(f'(no_connect (at {sx:.2f} {sy:.2f}) (uuid {U()}))')
            else: sheet.append(f'(label "{esc(netn)}" (at {sx:.2f} {sy:.2f} {180 if side=="L" else 0}) (fields_autoplaced) (effects (font (size 1.27 1.27)) (justify {"right" if side=="L" else "left"} bottom)) (uuid {U()}))')
    sym=ref
    libs.append(f'(symbol "dipstick:{sym}" (pin_names (offset 0.5) hide) (in_bom yes) (on_board yes) (property "Reference" "{re.match("[A-Z]+",ref).group(0)}" (at 0 {h/2+1.27:.2f} 0) {F}) (property "Value" "" (at 0 0 0) {F}) (property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide)) (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide)) (symbol "{sym}_0_1" (rectangle (start {-w/2} {h/2:.2f}) (end {w/2} {-h/2:.2f}) (stroke (width 0.15) (type default)) (fill (type background)))) (symbol "{sym}_1_1" {" ".join(pl)}))')
    extra=''.join(f'(property "{k}" "{esc(v)}" (at {x} {cy} 0) (effects (font (size 1.27 1.27)) hide))' for k,v in (('LCSC',p['lcsc']),('MPN',p['mpn']),('Note',p['note'])) if v)
    inst.append(f'(symbol (lib_id "dipstick:{sym}") (at {x:.2f} {cy:.2f} 0) (unit 1) (in_bom yes) (on_board yes) (dnp {"yes" if p["dnp"] else "no"}) (uuid {U()}) (property "Reference" "{ref}" (at {x:.2f} {cy-h/2-3.3:.2f} 0) {F}) (property "Value" "{esc(p["value"])}" (at {x:.2f} {cy-h/2-1.3:.2f} 0) {F}) (property "Footprint" "{esc(p["fp"])}" (at {x} {cy} 0) (effects (font (size 1.27 1.27)) hide)) (property "Datasheet" "" (at {x} {cy} 0) (effects (font (size 1.27 1.27)) hide)) {extra} '+' '.join(f'(pin "{esc(k)}" (uuid {U()}))' for k in pins)+f' (instances (project "vna" (path "/{ROOT}" (reference "{ref}") (unit 1)))))')
    inst+=sheet; y=cy+h/2+5.08
open('vna.kicad_sch','w').write(f'(kicad_sch (version 20230121) (generator dipstick) (uuid {ROOT}) (paper "A0") (title_block (title "DipStick VNA") (rev "A") (comment 1 "Generated from design.py. Each pin carries its net name; pins with the same name are connected.") (comment 2 "RF/audio core after NanoVNA-H4 Rev 4.4 (hugen79) and NanoVNA (edy555)")) (lib_symbols {" ".join(libs)}) {" ".join(inst)} (sheet_instances (path "/" (page "1"))))')
print('cols',round((x-40.64)/COLW)+1)
