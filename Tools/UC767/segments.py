"""Export XY segments for the C++ test from one SoccerProjectExporter ZIP.
Only recorded UC764 approaches with a subsequent running montage, known aim
and observed prelaunch are used. Optional --extend holds the last prelaunch velocity for at most 0.2 s.
"""
import csv,io,math,re,sys,zipfile
def read(z,name):
    with z.open(name) as fh:
        yield from csv.reader(io.TextIOWrapper(fh,encoding="utf-8-sig"))
with zipfile.ZipFile(sys.argv[1]) as z:
    for file in sorted(z.namelist()):
        if not file.endswith("TurnEvents.csv"):continue
        starts,aims,arms,cases={},{},{},[]
        for r in read(z,file):
            f,inst,event,data=r[1],r[7],r[8],r[9]
            if event=="HUMAN_UC764_RUN" and "begin=1" in data:
                fields=dict(re.findall(r'(\w+)=([^ ]+)',data))
                starts[fields['chargeId']]=(int(f),int(fields['profile'])-1,float(fields['speed']))
            if event=="HUMAN_UC683_SCAN" and "phase=ARM" in data:
                aims[f]=tuple(map(float,re.search(r'target=X=(\S+) Y=(\S+)',data).groups()))
            if event=="HUMAN_UC7662_ARM" and f in aims:
                key=re.search(r'chargeId=(\d+)',data)[1]
                if key in starts: arms[inst]=starts.pop(key),aims[f]
            if event=="HUMAN_UC7612_PRELAUNCH" and inst in arms:
                first,aim=arms.pop(inst)
                cases.append((first,aim,int(f)))
        pts,post={},{}
        for row in read(z,file.replace("TurnEvents.csv","TraceSamples.csv")):
            if row[8]!="1":continue
            if row[6]=="PRE_WORLD_ACTOR_TICK":pts[int(row[1])]=row
            if row[6]=="POST_WORLD_ACTOR_TICK":post[int(row[1])]=row
        for (start,profile,speed),aim,end in cases:
            if end<=start or any(f not in pts for f in range(start,end+1)):continue
            r=pts[start]
            yaw=math.degrees(2*math.atan2(float(r[25]),float(r[26])))
            rows=[(float(pts[f][4])-float(r[4]),pts[f][41],pts[f][42]) for f in range(start,end+1)]
            if rows[-1][0]>2 or any(b[0]<=a[0] for a,b in zip(rows,rows[1:])):continue
            if start not in post:continue
            # Actor runs after CharacterMovement. The ball has not integrated yet.
            if "--extend" in sys.argv and rows[-1][0]<2:
                last=pts[end]
                dt=min(.2,2-rows[-1][0])
                rows.append((rows[-1][0]+dt,float(last[41])+dt*float(last[44]),float(last[42])+dt*float(last[45])))
            print(profile,post[start][20],post[start][21],*aim,yaw,speed,r[5],len(rows))
            for row in rows:print(*row)
