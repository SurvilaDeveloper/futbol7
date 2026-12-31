import math, tempfile, zipfile, csv, io
from pathlib import Path
from analizar import Pose, nearest, search, analyze, compatible, motion
def row(ms,shift):
    # A ball moving at 500 cm/s crosses x=0 at 40 + shift.
    return Pose(ms,ms,ms/100,(0,0,10),(0,5,10),((ms-40-shift)*.5,0,10),
                (500,0,0),(0,0,95),(1,0,0),11,0,30)
for shift in (-12,0,14):
    run=[row(t,shift) for t in (10,25,42,60,78)]
    trial=search(run,40,40)
    assert trial['ajuste_ms']==shift and trial['simulado_gap']==-11
    assert search(run[:2],40,52)=={}
    assert not compatible(run[0],run[-1])
    run[2].v=(500,0,500)
    assert search(run,40,52)=={}
assert nearest((0,0,0),(10,0,0),(5,12,0),11)==(1,.5)
a,b=row(30,0),row(45,0)
assert motion(a,b,b,0)['rapidez_relativa']==500
with tempfile.TemporaryDirectory() as folder:
    f=Path(folder)/'trial.zip'
    def event(frame,label,data):
        return [0,frame,0,0,0,'','',4,'HUMAN_'+label,data]
    with zipfile.ZipFile(f,'w') as z:
        raw=io.StringIO()
        w=csv.writer(raw)
        w.writerow(event(1,'UC7662_ARM','profile=3 calibrated=1 leg=0 chargeId=3 retry=0 beginMs=40 endMs=52'))
        for t in (20,36,49,65):
            w.writerow(event(t,'UC766102_SAMPLE',f'age={t} ms={t} weight=0.4 gap=9 support=30 radius=11 ready={int(t>=40)} h=0/0/10 t=10/0/10 b=5/20/10 v=0/0/0 c=0/0/96 aim=1/0/0'))
        w.writerow(event(65,'UC76691_RESULT','launched=1'))
        z.writestr('session/TurnEvents.csv',raw.getvalue())
    q,d=analyze(f)
    assert len(q)==1 and q[0]['resultado']=='LANZADO' and q[0]['fuente']=='PRE_IMPACTO'
    assert [s['fase'] for s in d]==['antes','antes','ventana','despues']
print('UC766102 OK')
