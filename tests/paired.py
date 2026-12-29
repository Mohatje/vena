"""Alternate two or more release builds, with optional diagnostic probes.

Inputs are Harepath's generated fixtures. File operations and external edit tests
use separate disposable directories. Other tests are read-only.
"""
import argparse
from contextlib import ExitStack
import csv
from hashlib import sha256
import json
from math import ceil
from pathlib import Path
import re
from statistics import median
import subprocess
import sys
import time

import psutil

import measure_media
import perf
import external_edits

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = ROOT / ".local/fixtures"
CREATE = getattr(subprocess, "CREATE_NO_WINDOW", 0)
MIXED = "media-50000/Library"
LIBRARIES = {
    "space": ("space-55/Library",55),
    "films": ("uhd-1000/Library",1000),
    "mixed": (MIXED, 50000), "camera": ("camera-128/Library", 128),
    "screens": ("screens-64/Library", 64), "uhd": ("uhd-64/Library", 64),
    "clips": ("clips-20000/Library", 20000), "videos": ("subsets/videos/Library", 500),
    **{f"subset{i}": (f"subsets/{i}/Library", i) for i in (100, 1000, 10000)},
}
MEDIA = {**LIBRARIES, "launch": LIBRARIES["mixed"], "warp": LIBRARIES["mixed"],
         "grid4k": LIBRARIES["mixed"], "films4k": LIBRARIES["films"],
         "walk_grid4k": LIBRARIES["mixed"], "walk_films4k": LIBRARIES["films"],
         **{"walk_"+k:v for k,v in LIBRARIES.items()}}
CASES = {
    "scan1": ("--bench", 1000), "scan100": ("--bench", 100000),
    "start1": ("--bench-ui", 1000), "start100": ("--bench-ui", 100000),
    "start_warp": ("--bench-ui", 100000), "open_warp": ("--bench-navigation",100000),
    "open1": ("--bench-navigation", 1000), "open100": ("--bench-navigation", 100000),
}
EXTRA = ("scroll1","scroll100","scroll4k","scroll_warp","idle1","idle100","idle_warp")
DIAGNOSTIC = {"model1":"", "model100":"", "model_media":"", "tree":"", "listing":"-listing",
              "power":"-power", "keys":"-keys", "operations":"-ops", "submit4k":"-submit",
              "scroll_stages":"-stages"}
DIAGNOSTIC.update({"fill_"+name:"-fill" for name in ("mixed","grid4k","camera","screens","uhd","space","clips","films4k")})
DIAGNOSTIC.update({case:"-edits" for case in external_edits.COUNTS})
DEFAULT = [*CASES,"scroll100","mixed"]


def run(exe, args, idle=False):
    """Read the child's own CPU and resident bytes only for the idle sample."""
    extra = {}
    with subprocess.Popen([exe,*args], cwd=ROOT, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, creationflags=CREATE) as proc:
        try:
            if idle:
                child = psutil.Process(proc.pid)
                time.sleep(1.25)
                before = child.cpu_times()
                t0 = time.perf_counter()
                from interaction import gpu_bytes
                gpu=gpu_bytes(proc.pid)
                time.sleep(max(0,4 - (time.perf_counter()-t0)))
                after = child.cpu_times()
                elapsed = time.perf_counter()-t0
                cpu = (after.user+after.system-before.user-before.system)
                memory = child.memory_info()
                extra = dict(**gpu,rss_bytes=memory.rss, private_bytes=getattr(memory,"private",0),
                             cpu_one_core_pct=round(100*cpu/elapsed,4), threads=child.num_threads(),
                             handles=child.num_handles() if sys.platform=="win32" else child.num_fds())
            output, _ = proc.communicate(timeout=90)
        except BaseException:
            proc.kill()
            proc.communicate()
            raise
    data = output.decode("utf-8","replace")
    if proc.returncode:
        raise RuntimeError(f"{exe.name} exited with {proc.returncode}\n{data}")
    return data,extra


def actions(data):
    steps = {}
    for step,ns,rows,cursor,marks,tabs in re.findall(
            r"readback,(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)",data):
        steps[int(step)]=int(ns)
    if list(steps)!=list(range(1,68)):
        raise ValueError(f"Incomplete action trace\n{data}")
    # Groups are sums of individual input -> GPU readback durations.
    names = {1:"reverse",2:"restore",3:"jump",4:"shift_end",29:"clear_shift",
             30:"mark_all",31:"clear_all",32:"show_filter",33:"first_filter_key",
             43:"escape_filter",44:"palette",45:"palette_type",46:"escape_palette",
             47:"split",48:"switch_pane",49:"unsplit",50:"refresh",51:"new_tab",
             52:"close_tab",53:"show_hidden",54:"hide_hidden",55:"hide_preview",
             56:"show_preview",57:"size",58:"modified",59:"name",
             60:"back",61:"forward",62:"back_again",63:"forward_again",
             64:"path",65:"type_path",66:"complete",67:"escape_path"}
    metrics = {k+"_ns":steps[n] for n,k in names.items()}
    for key,lo,hi in [("shift_24",5,28),("type_test",33,36),("extend_filter",37,42),("all_67",1,67)]:
        metrics[key+"_ns"] = sum(steps[i] for i in range(lo,hi+1))
    return metrics,list(steps.values())


def record(exe, case):
    # The submit probe replays the same view. Only its 120 intermediate
    # readbacks are omitted. The final image is still synchronized.
    if case == "submit4k":
        case = "grid4k"
    if case in CASES:
        values = perf.trial(exe,*CASES[case], software=case.endswith("_warp"))
        values.pop("case")
        return values,[]
    if case.startswith("fill_"):
        target=case.removeprefix("fill_")
        folder,n=MEDIA[target]
        width,height=(3840,2160) if target in ("grid4k","films4k") else (1200,750)
        data,_=run(exe,[*(["--fixed-viewport"] if width==3840 else []),"--width",str(width),"--height",str(height),"--bench-media",FIXTURES/folder])
        values={k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",data)
                if k.startswith("fill") or k in ("entries","cell_counts","assembled")}
        expected=675 if target in ("grid4k","films4k") else 48
        assert values["entries"]==n and values["cell_counts"]==values["assembled"]==expected,data
        times=[values["fill"+label+"_us"] for label in ("_first","25","50","75","90","100")]
        assert times[0]>0 and times==sorted(times),data
        return values,[]
    if case in MEDIA:
        folder,n = MEDIA[case]
        walk=case.startswith("walk_")
        hd=case.removeprefix("walk_") in ("grid4k","films4k")
        raw,frames = measure_media.profile(exe,FIXTURES/folder,walk,case=="warp",None,
                                          case=="launch",(3840,2160) if hd else (1200,750))
        assert raw["entries"]==n and raw["visible"]==min(n,675 if hd else 48),raw
        assert raw["failed"]==raw["fallback"]==raw.get("missing_cells",0)==0,raw
        if walk:
            assert raw["covered"]==n and raw["shown_cells"]>=n and raw["decoded"]+raw.get("disk_hits",0)>=n,raw
            raw["cells_per_sec"]=round(n*1e6/raw["elapsed_us"],3)
        return raw,frames
    if case=="keys":
        data,_=run(exe,["--bench-navigation",FIXTURES/"100000"])
        return actions(data)
    if case=="operations":
        from operations import exercise
        return exercise(exe,run),[]
    n=1000 if case.endswith("1") else 100000
    if case.startswith("model") or case in ("tree","listing","power"):
        args=[FIXTURES/str(n),str(n)]
        required={"search_ns","open_ns","complete_ns","sort_kind_ns","batch_roots_ns"}
        if case=="model_media":
            args=[FIXTURES/MIXED,"50000"]
            required={"open_ns","sort_kind_ns","sort_size_ns","sort_modified_ns","sort_name_ns"}
        elif case=="power":
            required={"folder_list_ns","folder_fuzzy_ns","lazy_workspace_ns","mark_matches_ns",
                      "invert_ns","same_extension_ns","save_all_ns","restore_all_ns"}
        elif case=="listing":
            required={"native_names_ns","read_entries_ns","directory_ns","already_sorted_ns","numbered_ns",
                      "common_prefix_ns","nested_ns","unicode_ns","mixed_ns"}
        elif case=="tree":
            args=[FIXTURES/"project-tree","tree"]
            required={"many_ns","specific_ns","none_ns"}
        data,_=run(exe,args)
        values = {k+"_ns":int(v) for k,v in re.findall(r"^(\w+),(\d+),\d+\r?$",data,re.M)}
        if not required<=values.keys():
            raise ValueError(data)
        return values,[]
    idle=case.startswith("idle")
    args = ["--fixed-viewport","--width","3840","--height","2160"] if case=="scroll4k" else []
    if case.endswith("_warp"):
        args.append("--software")
    data,values=run(exe,[*args,"--bench-idle" if idle else "--bench-scroll",FIXTURES/str(n)],idle)
    values.update((k,int(v)) for k,v in re.findall(r"(\w+)=(\d+)",data))
    if idle:
        assert values["entries"]==n and values["idle_us"]>=6000000
    else:
        assert values["frames"]==120 and values["top"]==360
        if case=="scroll_stages":
            work = sum(values[name+"_us"] for name in ("input","art","layout","present","fence"))
            assert 0 < work <= values["scroll_us"], data
    return values,[]


def resolve(label, release, case, probes):
    if case in DIAGNOSTIC:
        return probes/(label+DIAGNOSTIC[case]+(".exe" if sys.platform=="win32" else ""))
    return release


def summary(path):
    groups={}
    with path.open(newline="") as src:
        for record in csv.DictReader(src):
            if int(record["trial"])<=0:
                continue
            for key,number in json.loads(record["values"]).items():
                groups.setdefault((record["case"],key,record["label"]),[]).append(number)
    with path.with_suffix(".summary.csv").open("w",newline="") as dest:
        table=csv.writer(dest)
        table.writerow(["case","metric","label","n","min","median","p95","max"])
        for key,x in sorted(groups.items()):
            x.sort()
            table.writerow([*key,len(x),x[0],median(x),x[ceil(len(x)*.95)-1],x[-1]])


def compare(args):
    targets={}
    for spec in args.build:
        name,sep,path=spec.partition("=")
        if not sep or not re.fullmatch(r"[a-zA-Z0-9_-]+",name) or name in targets:
            raise SystemExit("Use a distinct LABEL=EXECUTABLE for each build")
        targets[name]=Path(path).resolve()
    if args.rounds<1 or args.warmup<0:
        raise SystemExit("Choose at least one measured round and zero or more warmups")
    labels=list(targets)
    paths={(name,case):resolve(name,path,case,args.probes.resolve())
           for name,path in targets.items() for case in args.cases}
    hashes={path:sha256(path.read_bytes()).hexdigest() for path in set(paths.values())}
    args.output.parent.mkdir(exist_ok=True,parents=True)
    with args.output.open("x",newline="") as out, ExitStack() as fixtures:
        writer=csv.writer(out)
        writer.writerow(["case","trial","slot","label","sha256","values","frames"])
        for c,case in enumerate(args.cases):
            count=external_edits.COUNTS.get(case)
            if count:
                live=fixtures.enter_context(external_edits.directory(case))
            for i in range(1-args.warmup,args.rounds+1):
                start=(i-1+c)%len(labels)
                order=labels[start:]+labels[:start]
                for pos,label in enumerate(order):
                    path=paths[label,case]
                    psutil.cpu_percent()
                    if count:
                        data,frames=external_edits.observe(path,live,count,i)
                    else:
                        data,frames=record(path,case)
                    if "system_cpu_pct" not in data:
                        data["system_cpu_pct"]=psutil.cpu_percent()
                    writer.writerow([case,i,pos+1,label,hashes[path],json.dumps(data,sort_keys=True),
                                     json.dumps(frames)])
                    out.flush()
            print(f"{case}: {args.rounds} rounds with {len(labels)} builds",flush=True)
    summary(args.output)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build",action="append",required=True,metavar="LABEL=FILE")
    parser.add_argument("--probes",type=Path,default=ROOT/"out/perf")
    parser.add_argument("--cases",nargs="+",choices=[*CASES,*EXTRA,*MEDIA,*DIAGNOSTIC],default=DEFAULT)
    parser.add_argument("--rounds",type=int,default=20)
    parser.add_argument("--warmup",type=int,default=1)
    parser.add_argument("--output",type=Path,required=True)
    compare(parser.parse_args())
