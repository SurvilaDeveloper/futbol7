"""Read Exporter 8.4 ZIPs directly. Output one CSV row per selected shot attempt."""
import csv
import io
import re
import sys
import zipfile
from collections import defaultdict

def read_session(stream, name):
    attempts, launches, scans, contexts = [], [], {}, {}
    by_charge, options, poses = defaultdict(list), defaultdict(list), defaultdict(list)
    cancels, team = [], None
    for idx, row in enumerate(csv.DictReader(stream)):
        stage = row["stage"]
        if not (stage.startswith("HUMAN_UC7615_") or stage in (
                "HUMAN_UC7614_SELECT","BALL_UC64_LAUNCH","BALL_UC681_CANCEL")):
            continue
        d = dict(re.findall(r"(\w+)=([^ ]+)", row["detail"]))
        d.update(idx=idx, t=float(row["wallElapsedS"]),frame=row["frame"])
        if stage=="BALL_UC64_LAUNCH":
            if d.get("kicker","").startswith("ThirdPersonCharacter"):
                team=d.get("kickerTeam")
            launches.append(d)
        elif stage=="BALL_UC681_CANCEL":
            if d.get("shooter","").startswith("ThirdPersonCharacter"):
                cancels.append(d)
        elif stage=="HUMAN_UC7614_SELECT":
            attempts.append(d)
        elif stage.endswith("_SCAN"):
            scans[d["id"]]=d
            by_charge[d["chargeId"]].append(d)
        elif stage.endswith("_CONTEXT"):
            contexts[d["id"]]=d
        elif stage.endswith("_OPTION"):
            options[d["id"]].append(d)
        elif stage.endswith("_OBS") and d.get("refValid")=="1":
            poses[d["id"]].append(d)
    previous={}
    for i,a in enumerate(attempts):
        c=a["chargeId"]
        end=attempts[i+1]["idx"] if i+1<len(attempts) else float("inf")
        prev=previous.get(c)
        previous[c]=a
        intervening=[e for e in launches if prev and prev["idx"]<e["idx"]<a["idx"]
                     and not e.get("kicker","").startswith("ThirdPersonCharacter")]
        def who(e):
            other=e.get("kickerTeam")
            side="unknown" if team not in ("0","1") or other not in ("0","1") else (
                "opponent" if team!=other else "teammate")
            return "/".join((side,e.get("kicker","?"),e.get("intent","?")))
        scan=next((r for r in reversed(by_charge[c]) if r["frame"]==a["frame"]
                   and r["route"]==a["route"] and r["idx"]<a["idx"]),{})
        key=scan.get("id","")
        ctx=contexts.get(key,{})
        candidates=options[key]
        chosen=next((x for x in candidates if x["selected"]=="1"),{})
        strong=[x for x in candidates if x["q"]=="3" and x["contact"]=="1"]
        strong.sort(key=lambda x:(abs(int(x["startMs"])),int(x["hitMs"]),float(x["gap"])))
        best=strong[0] if strong else {}
        observed=min(poses[key],key=lambda x:float(x["refGap"]),default={})
        cancel=next((r["reason"] for r in cancels if a["idx"]<r["idx"]<end and r["t"]-a["t"]<1), "")
        # DIRECT logs SELECT after its impulse. The montage route logs it before.
        shot=next((e for e in launches if e.get("kicker","").startswith("ThirdPersonCharacter")
                   and e.get("method")=="CHARGE" and (
                    (a["route"]=="DIRECT" and e["frame"]==a["frame"] and e.get("route")=="DIRECT") or
                    (a["route"]=="MONTAGE" and a["idx"]<e["idx"]<end and e.get("route")=="KICK_MONTAGE"))),{})
        yield dict(session=name,seconds=round(a["t"],3),charge=c,scan=key,route=a["route"],clip=a["clip"],
                   launch=shot.get("launchId",""),cancel=cancel,repeat=int(bool(prev)),
                   between="|".join(map(who,intervening)),lastTouch=ctx.get("touch",""),changed=ctx.get("changed",""),
                   speed=scan.get("speed",""),chosenQ=chosen.get("q",""),chosenGap=chosen.get("gap",""),
                   chosenStartMs=chosen.get("startMs","") if chosen.get("hitMs","-1")!="-1" else "",
                   chosenNowGap=chosen.get("nowGap",""),bestCalibrated=best.get("clip",""),
                   startMs=best.get("startMs",""),hitMs=best.get("hitMs",""),
                   refMin=observed.get("refGap",""),refAgeMs=observed.get("ageMs",""))
def main(paths):
    writer=None
    for path in paths:
        with zipfile.ZipFile(path) as z:
            for item in sorted(z.namelist()):
                if item.split("/")[-1]!="TurnEvents.csv":continue
                with z.open(item) as f, io.TextIOWrapper(f,encoding="utf-8-sig",newline="") as stream:
                    for row in read_session(stream,item.rpartition("/")[0] or path):
                        if writer is None:
                            writer=csv.DictWriter(sys.stdout,fieldnames=list(row),lineterminator="\n")
                            writer.writeheader()
                        writer.writerow(row)
    if writer is None:raise SystemExit("No UC7.6.1.4 or UC7.6.1.5 shot selections found.")
if __name__=="__main__":
    main(sys.argv[1:])
