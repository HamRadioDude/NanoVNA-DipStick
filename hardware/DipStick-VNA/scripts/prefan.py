import pcbnew,re,sys,os
HERE=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,HERE); from stitch import stitch
b=pcbnew.LoadBoard('vna.kicad_pcb'); stitch(b,fan=True,grid=False,lock=True); b.Save('vna_fan.kicad_pcb')
import shutil; shutil.copy('vna.kicad_pro','vna_fan.kicad_pro')
b=pcbnew.LoadBoard('vna_fan.kicad_pcb'); print(pcbnew.ExportSpecctraDSN(b,'vna.dsn'))
t=open('vna.dsn').read(); t2=re.sub(r'(\(layer In1\.Cu\s+\(type )signal',r'\1power',t); assert t!=t2; open('vna.dsn','w').write(t2)
print('protect',t2.count('(type protect)'),'vias in wiring',len(re.findall(r'\(via ',t2[t2.find('(wiring'):])))
