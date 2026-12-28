"""Check the embedded coefficients. Use --write to refresh them from UC762_perfiles.csv."""
from pathlib import Path
import csv, math,sys
here=Path(__file__).resolve().parent
dest=here.parents[1]/'Source/ThirdPersonCpp/SoccerInverseUC763.h'
with (here/'UC762_perfiles.csv').open(encoding='utf-8-sig') as f:
    rows=list(csv.DictReader(f,delimiter=';'))
names=['AM_Soccer_Running_{}_Leg_Pass','AM_Soccer_Running_{}_Leg_Side_Pass','AM_Strike_{}_Leg_Foward_Jog']
fields='angulo_grados pelota_x_modelo_cm pelota_y_modelo_cm pie_x_cm pie_y_cm pie_z_cm apoyo_x_cm apoyo_y_cm apoyo_z_cm velocidad_xy_cm_s'.split()
lines=[]
if len(rows)!=6:raise ValueError('Expected six profiles')
for i,r in enumerate(rows):
    if r['montaje']!=names[i//2].format(['Left','Right'][i%2]):raise ValueError(r['montaje'])
    times=[int(r[k]) for k in ('inicio_ms','centro_ms','fin_ms')]
    vals=[float(r[k].replace(',','.')) for k in fields]
    if not (0<=times[0]<=times[1]<=times[2]<=120 and all(map(math.isfinite,vals)) and vals[1]>0 and vals[-1]>0):raise ValueError(r)
    lines.append('        {"'+r['montaje']+'", '+', '.join(map(str,times))+', '+', '.join(f'{v:.2f}f' for v in vals)+'},')
s=dest.read_text()
a=s.index('// BEGIN UC762')+len('// BEGIN UC762')
b=s.index('    // END UC762',a)
new=s[:a]+'\n'+'\n'.join(lines)+'\n'+s[b:]
if '--write' in sys.argv:dest.write_text(new)
elif new!=s:raise SystemExit('Profile mismatch')
print('6 profiles OK')
