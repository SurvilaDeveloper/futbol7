"""python AuditarUC7676.py exportacion.zip salida.csv"""
import csv
import io
import math
import re
import sys
import zipfile
from collections import Counter


def records(z, path):
    with z.open(path) as data:
        yield from csv.DictReader(io.TextIOWrapper(data, encoding="utf-8-sig"))


def field(s, key):
    m = re.search(r"(?:^| )" + key + r"=([^ ]+)", s)
    return m[1] if m else ""


def audit(z, folder):
    launches, contacts, orders, resumes = {}, {}, {}, {}
    for event in records(z, folder+"TurnEvents.csv"):
        frame, stage, data = event["frame"], event["stage"], event["detail"]
        charge = field(data, "chargeId")
        if stage == "HUMAN_UC76742_RESUME":
            resumes[charge] = (float(event["worldTimeS"]), field(data, "early"), field(data, "elapsedMs"))
        if stage == "HUMAN_UC7617_CONTACT":
            contacts[frame] = field(data, "leg")
        if stage == "HUMAN_UC7612_PRELAUNCH":
            orders[frame] = charge
        if stage == "BALL_UC64_LAUNCH" and field(data, "intent") == "SHOT":
            if not field(data, "kicker").startswith("ThirdPersonCharacter"):
                continue
            v = re.search(r"after=X=([^ ]+) Y=([^ ]+)", data)
            if v:
                launches[frame] = (float(event["worldTimeS"]), field(data, "kicker"),
                                   float(v[1]), float(v[2]))
    poses = {}
    for r in records(z, folder+"TraceSamples.csv"):
        f = r["frame"]
        if f in launches and r["playerControlled"] == "1" and r["actor"].endswith("."+launches[f][1]):
            poses[f, r["phase"]] = r
    for f, (time, actor, vx, vy) in launches.items():
        charge = orders.get(f,"")
        out = dict(session=folder.strip("/"), frame=f, chargeId=charge)
        if charge and charge in resumes and 0 <= time-resumes[charge][0] <= 2.1:
            t, early, elapsed = resumes[charge]
            out.update(early=early, carryMs=elapsed, resumeToShotMs=round(1000*(time-t),2))
        a, b = poses.get((f,"PRE_WORLD_ACTOR_TICK")), poses.get((f,"POST_WORLD_ACTOR_TICK"))
        if not a or not b or math.hypot(vx,vy)<1:
            yield dict(out,status="SIN_DATOS")
            continue
        clip = b["montage"].split(".")[-1]
        leg = {"0":"left","1":"right"}.get(contacts.get(f))
        inferred = "left" if "Left" in clip else "right" if "Right" in clip else ""
        out.update(clip=clip, leg=leg or inferred, source="contact" if leg else "clip",
                   weight=b["instanceWeight"], cursor=b["montagePositionS"])
        if not inferred or (leg and leg!=inferred):
            yield dict(out,status="PIE_INCIERTO")
            continue
        def angle(x,y):
            return round(math.degrees(math.atan2(abs(x*vy-y*vx),x*vx+y*vy)),2)
        yaw = 2*math.atan2(float(b["actorQz"]),float(b["actorQw"]))
        out.update(bodyDeg=angle(math.cos(yaw),math.sin(yaw)))
        for part in ("Foot","Toe"):
            key = inferred+part
            x,y = (float(b[key+c])-float(a[key+c]) for c in "XY")
            out[part+"Cm"] = round(math.hypot(x,y),3)
            if math.hypot(x,y)>1:
                out[part+"Deg"] = angle(x,y)
        status = "MEDIBLE"
        if not b["instanceWeight"] or not b["montagePositionS"]:
            status="SIN_PESO_REGISTRADO"
        elif float(b["instanceWeight"])<=.001 or float(b["montagePositionS"])<=.00001:
            status="INICIO"
        elif a["montageInstanceId"]!=b["montageInstanceId"] or a["montage"]!=b["montage"]:
            status="TRANSICION"
        elif min(out["ToeCm"],out["FootCm"])<=1:
            status="MOVIMIENTO_MINIMO"
        elif min(out.get("ToeDeg",0),out.get("FootDeg",0))>90:
            status="OPUESTO"
        elif max(out.get("ToeDeg",0),out.get("FootDeg",0))>90:
            status="DISCREPANCIA"
        yield dict(out,status=status)


if __name__ == "__main__":
    if len(sys.argv)!=3:
        sys.exit(__doc__)
    with zipfile.ZipFile(sys.argv[1]) as z:
        folders = sorted(p[:-len("TurnEvents.csv")] for p in z.namelist() if p.endswith("TurnEvents.csv"))
        if not folders:
            sys.exit("Falta TurnEvents.csv")
        result = [row for folder in folders for row in audit(z,folder)]
    with open(sys.argv[2],"x",encoding="utf-8-sig",newline="") as dest:
        writer=csv.DictWriter(dest,fieldnames="session frame chargeId early carryMs resumeToShotMs clip leg source weight cursor bodyDeg FootCm FootDeg ToeCm ToeDeg status".split())
        writer.writeheader()
        writer.writerows(result)
    print(len(result), Counter(r["status"] for r in result))
