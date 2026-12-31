"""Python 3.9+. Usage: python analizar.py SoccerProjectExporter.zip output_dir"""
import csv, io, math, re, sys, zipfile
from pathlib import Path
from dataclasses import dataclass, field

def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def mul(a,k): return tuple(x*k for x in a)
def lerp(a,b,k): return tuple(x+(y-x)*k for x,y in zip(a,b))
def unit(v): return mul(v,1/max(1e-9,math.hypot(*v)))
def vec(s): return tuple(map(float,s.split('/')))
def angle(v,d):
    if math.hypot(*v[:2])<1 or math.hypot(*d[:2])<.5: return None
    return math.degrees(math.acos(max(-1,min(1,dot(unit(v[:2]),unit(d[:2]))))))

def nearest(h,t,b,r):
    axis=sub(t,h)
    u=min(1,max(0,dot(sub(b,h),axis)/max(1e-9,dot(axis,axis))))
    return math.dist(b,lerp(h,t,u))-r,u

@dataclass
class Pose:
    age:float
    ms:float
    w:float
    h:tuple
    t:tuple
    b:tuple
    v:tuple
    c:tuple
    aim:tuple
    r:float
    gap:float
    support:float
    ready:str=''

@dataclass
class Attempt:
    arm:dict
    target:tuple
    result:str='INCOMPLETO'
    samples:dict=field(default_factory=dict)
    checks:dict=field(default_factory=dict)
    pre:int=-1

def compatible(a,b):
    dt=b.age-a.age
    return (0<dt<=40 and 0<b.ms-a.ms<=min(60,2*dt+.5) and
            math.dist(a.h,b.h)<=65 and math.dist(a.t,b.t)<=65 and
            math.dist(a.c,b.c)<=8 and math.dist(a.b,b.b)<=25 and
            math.dist(a.v,b.v)<=100 and not (a.v[2]<-5 and b.v[2]>5) and
            math.dist(sub(b.b,a.b),mul(lerp(a.v,b.v,.5),dt*.001))<=3)

def motion(a,b,s,u):
    k=1000/(b.age-a.age)
    v=mul(sub(lerp(b.h,b.t,u),lerp(a.h,a.t,u)),k)
    rel=sub(v,s.v)
    return dict(vx=v[0],vy=v[1],vz=v[2],rapidez_pie=math.hypot(*v),
                angulo_tiro=angle(v,s.aim),rapidez_relativa=math.hypot(*rel),
                cierre=dot(rel,unit(sub(s.b,lerp(s.h,s.t,u)))))

def search(poses,lo,hi):
    # Shift the start of the montage while holding the observed foot path
    # fixed. Positive delay pairs the same pose with a later ball position.
    # Compare only measured continuous runs covering the entire window.
    runs=[]
    for s in poses:
        if not runs or not compatible(runs[-1][-1],s): runs.append([])
        runs[-1].append(s)
    for run in runs:
        if run[0].ms>lo or run[-1].ms<hi: continue
        def sample(t,key,attr):
            for a,b in zip(run,run[1:]):
                x,y=getattr(a,key),getattr(b,key)
                if x-1e-6<=t<=y+1e-6:
                    w=(t-x)/(y-x)
                    v,z=getattr(a,attr),getattr(b,attr)
                    return lerp(v,z,w) if isinstance(v,tuple) else v+w*(z-v)
        foot=[]
        for n in range(2*(hi-lo)+1):
            m=lo+.5*n
            foot.append((m,sample(m,'ms','age'),sample(m,'ms','h'),sample(m,'ms','t')))
        trials={}
        for shift in range(-25,26):
            if foot[0][1]+shift<run[0].age or foot[-1][1]+shift>run[-1].age: continue
            trials[shift]=min((nearest(h,t,sample(age+shift,'age','b'),run[0].r)[0],m)
                              for m,age,h,t in foot)
        if 0 not in trials: return {}
        best=min(trials,key=lambda k:(round(trials[k][0],4),abs(k)))
        effective=[k for k in trials if trials[k][0]<=10]
        first=min(effective,key=abs) if effective else None
        return dict(ajuste_minimo_10cm_ms=first,ventana_gap=trials[0][0],minimo_ms=trials[0][1],
                    desde_ms=min(trials),hasta_ms=max(trials),ajuste_ms=best,
                    simulado_gap=trials[best][0],simulado_ms=trials[best][1])
    return {}

def rows(z,path):
    with z.open(path) as f:
        yield from csv.reader(io.TextIOWrapper(f,encoding='utf-8-sig',newline=''))

def session(z,path):
    shots={}; targets={}; launches=set()
    for r in rows(z,path):
        name=r[8]
        if name=='BALL_UC64_LAUNCH' and 'kicker=ThirdPersonCharacter' in r[9]:
            launches.add(int(r[1]))
        if not name.startswith('HUMAN_UC'): continue
        i=r[7]; f=int(r[1])
        if name=='HUMAN_UC683_SCAN' and 'phase=ARM' in r[9]:
            m=re.search(r'target=X=(\S+) Y=(\S+) Z=(\S+)',r[9])
            if m: targets[f]=tuple(map(float,m.groups()))
        if name!='HUMAN_UC7662_ARM' and i not in shots: continue
        d=dict(re.findall(r'(\w+)=([^ ]+)',r[9]))
        if name=='HUMAN_UC7662_ARM':
            if d['profile'] in ('3','4') and d['calibrated']=='1':
                shots[i]=Attempt(d,targets.get(f))
            continue
        x=shots[i]
        if name=='HUMAN_UC766102_SAMPLE':
            x.samples[f]=Pose(float(d['age']),float(d['ms']),float(d['weight']),
                *(vec(d[k]) for k in ('h','t','b','v','c','aim')),
                float(d['radius']),float(d['gap']),float(d['support']),d['ready'])
        elif name=='HUMAN_UC7662_CHECK' and d['pose']=='1' and 0<float(d['ageMs'])<=120 and float(d['cursorMs'])>0:
            x.checks[f]=d
        elif name=='HUMAN_UC7613_CONTACT': x.result=d['result']
        elif name=='HUMAN_UC7617_ABORT' and x.result!='MISS': x.result=d['reason']
        elif name=='HUMAN_UC7612_PRELAUNCH': x.pre=f
        elif name=='HUMAN_UC76691_RESULT': x.result='LANZADO' if d['launched']=='1' else 'CANCELADO'
    for x in shots.values():
        if x.pre in launches: x.result='LANZADO'
    # Legacy exports only. Avoid post-launch rows and mismatched poses.
    legacy={i:x for i,x in shots.items() if not x.samples}
    if legacy:
        for r in rows(z,path.replace('TurnEvents.csv','TraceSamples.csv')):
            if r[6]!='POST_WORLD_ACTOR_TICK' or r[8]!='1' or r[12] not in legacy: continue
            x=legacy[r[12]]; f=int(r[1])
            if f not in x.checks or f in launches or (x.pre>=0 and f>=x.pre): continue
            d=x.checks[f]; j=48+6*int(x.arm['leg'])
            def xyz(k): return tuple(map(float,r[k:k+3]))
            h,t,b,v,c=map(xyz,(j,j+3,41,44,20))
            radius=float(r[47]);gap=float(d['kickGap'])
            if abs(float(r[14])*1000-float(d['cursorMs']))>.1 or abs(nearest(h,t,b,radius)[0]-gap)>.15: continue
            direction=unit(sub(x.target,b)[:2])+(0.,) if x.target else (0.,0.,0.)
            x.samples[f]=Pose(float(d['ageMs']),float(d['cursorMs']),float(r[15]),h,t,b,v,c,
                              direction,radius,gap,float(d['supportGap']))
    return shots,legacy

def analyze(filename):
    summary=[];detail=[]
    with zipfile.ZipFile(filename) as z:
        for n,path in enumerate(sorted(p for p in z.namelist() if p.split('/')[-1]=='TurnEvents.csv'),1):
            shots,legacy=session(z,path)
            for i,x in shots.items():
                lo,hi=int(x.arm['beginMs']),int(x.arm['endMs'])
                base=dict(sesion=n,instancia=i,pie='I' if x.arm['profile']=='3' else 'D',
                          carga=x.arm['chargeId'],reintento=x.arm['retry'],resultado=x.result,
                          fuente='POST' if i in legacy else 'PRE_IMPACTO')
                ps=list(x.samples.values()); items=[]
                for j,s in enumerate(ps):
                    _,u=nearest(s.h,s.t,s.b,s.r)
                    phase='antes' if s.ms<lo else 'despues' if s.ms>hi else 'ventana'
                    m={}
                    if j and compatible(ps[j-1],s):
                        m=dict(metodo='atras',**motion(ps[j-1],s,s,u))
                    elif j+1<len(ps) and compatible(s,ps[j+1]):
                        m=dict(metodo='adelante',**motion(s,ps[j+1],s,u))
                    item=dict(ms=s.ms,edad_ms=s.age,fase=phase,peso=s.w,gap=s.gap,
                              apoyo_gap=s.support,habilitado=s.ready,rapidez_pelota=math.hypot(*s.v),**m)
                    items.append(item)
                    detail.append(dict(**base,**item,**{k+axis:v for k,p in
                        [('tobillo',s.h),('punta',s.t),('pelota',s.b),('cuerpo',s.c),('vel_pelota',s.v),('direccion',s.aim)]
                        for axis,v in zip('XYZ',p)}))
                best=min(items,key=lambda row:row['gap']) if items else {}
                trial=search(ps,lo,hi) if x.result=='MISS' else {}
                summary.append(dict(**base,muestras=len(ps),**best,**trial))
    return summary,detail

def save(dest,data):
    fields=list(dict.fromkeys(k for r in data for k in r))
    with dest.open('w',encoding='utf-8-sig',newline='') as f:
        out=csv.DictWriter(f,fields,delimiter=';')
        out.writeheader()
        for r in data: out.writerow({k:format(v,'.4f').replace('.',',') if isinstance(v,float) else v for k,v in r.items()})

if __name__=='__main__':
    results,samples=analyze(sys.argv[1])
    if not results: raise SystemExit('Sin Side Pass calibrados')
    folder=Path(sys.argv[2]);folder.mkdir(parents=True,exist_ok=True)
    save(folder/'Intentos.csv',results);save(folder/'Recorrido.csv',samples)
    print(len(results),'intentos y',len(samples),'muestras')
