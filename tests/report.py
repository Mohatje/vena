"""Validate paired runs and build a portable, offline report without private paths."""
import argparse
import csv
from collections import defaultdict
from hashlib import sha256
import io
import json
from math import ceil, isfinite
from pathlib import Path
import re
from statistics import median
import zipfile

from compare import HERE, PLAN
from session_data import collect
from keyboard import collect_keyboard


def decode(s):
    if not s:
        raise ValueError("Missing data")
    value=json.loads(s)
    if not isinstance(value,dict) or not value or not all(type(v) in (int,float) and isfinite(v) and v>=0 for v in value.values()):
        raise ValueError("Expected finite metrics")
    return value


# Counts are deliberately independent from the runner. A broad case must
# exercise its intended data set even when both applications agree.
COUNTS = {
    "mixed":50000,"launch":50000,"grid4k":50000,"warp":50000,
    "films":1000,"films4k":1000,
    "clips":20000,"camera":128,"screens":64,"uhd":64,"videos":500,"space":55,
    "subset100":100,"subset1000":1000,"subset10000":10000,
}


def validate(case, group, values, frames):
    if group=="fill":
        target=case.removeprefix("fill_")
        expected=675 if target in ("grid4k","films4k") else 48
        times=[values["fill"+label+"_us"] for label in ("_first","25","50","75","90","100")]
        if not (values["entries"]==COUNTS[target] and values["cell_counts"]==values["assembled"]==expected
                and 0<times[0] and times==sorted(times)):
            raise ValueError(f"Incorrect screen coverage {case}")
    if group=="edits":
        names=("create","write","replace","rename","add_64","remove_64","delete")
        if not (len(frames)==values["edits"]==28 and min(frames)>0 and values["redraws"]>=28
                and values["entries"]=={"changes1":1000,"changes50":50000}[case]
                and values["edit_us"]==median(frames) and values["edit_p95_us"]==sorted(frames)[26]
                and values["worst_us"]==max(frames) and values["writer_us"]<=values["edit_us"]):
            raise ValueError(f"Incomplete edit sequence {case}")
        for i,name in enumerate(names):
            if not values[name+"_io_us"]<=values[name+"_us"]==median(frames[i::7]):
                raise ValueError(f"Incorrect {name} timing {case}")
    if group=="desktop":
        if case.startswith("scroll"):
            if values["frames"]!=120 or values["top"]!=360:
                raise ValueError(f"Incomplete list scroll {case}")
        else:
            count=1000 if case.endswith("1") else 100000
            if values["files"]!=count or values["matches"]!=count//8:
                raise ValueError(f"Incorrect fixture {case}")
            if not case.startswith("scan") and (values["readbacks"]<7 or not 0<values["first_count"]<=count):
                raise ValueError(f"Missing desktop readback {case}")
    if group=="idle":
        expected=1000 if case=="idle1" else 100000
        if values["entries"]!=expected or values["idle_us"]<6000000:
            raise ValueError(f"Incomplete idle sample {case}")
    if group in ("media","sizes","pages","library","ultra","motion0","motion16"):
        count=COUNTS[case.removeprefix("walk_")]
        capacity,columns=(675,27) if case in ("grid4k","films4k") else (48,6)
        if not values["viewport_us"] or values["entries"]!=count or values["visible"]!=min(capacity,count):
            raise ValueError(f"Incorrect grid or fixture for {case}")
        if case.startswith("walk_"):
            if values["last"]!=count or values["decoded"]<count or values["pages"]!=ceil(count/capacity):
                raise ValueError(f"Skipped a page in {case}")
            if values["cells_per_sec"]!=round(count*1e6/values["elapsed_us"],3):
                raise ValueError(f"Incorrect throughput for {case}")
        else:
            if values["frames"]!=120 or len(frames)!=120 or values["end_failed"] or values["extra_decodes"]:
                raise ValueError(f"Incomplete grid scroll {case}")
            top=min(120,max(0,ceil((count-capacity)/columns)))*columns
            if values["top"]!=top or values["end_shown"]!=min(count-top,capacity) or values["reused"]!=values["visible"]:
                raise ValueError(f"Incorrect final screen or cold cache during scroll of {case}")
            if max(frames)!=values["worst_us"] or sum(us>16667 for us in frames)!=values["over_16ms"]:
                raise ValueError(f"Inconsistent scroll times in {case}")
        if group.startswith("motion") and values["opportunities"]!=120*values["visible"]:
            raise ValueError("Missing coverage samples")


def rows_for(path, cases, n, warm):
    data=defaultdict(dict)
    hashes={}
    with path.open(encoding="utf-8",newline="") as src:
        reader=csv.DictReader(src)
        if reader.fieldnames!=["case","trial","slot","label","sha256","values","frames"]:
            raise ValueError(f"Unexpected columns in {path.name}")
        for row in reader:
            case,label=row["case"],row["label"]
            trial,slot=int(row["trial"]),int(row["slot"])
            digest=row["sha256"]
            if case not in cases or label not in ("old","new") or not re.fullmatch("[0-9a-f]{64}",digest):
                raise ValueError(f"Unexpected record in {path.name}")
            if slot!=1+((trial-1+cases.index(case)+(label=="new"))%2):
                raise ValueError(f"Incorrect slot {case} {trial}")
            if not 1-warm<=trial<=n or (trial,label) in data[case]:
                raise ValueError(f"Unexpected trial in {path.name}")
            asset=hashes.setdefault(case,{})
            if asset.setdefault(label,digest)!=digest:
                raise ValueError(f"Binary changed mid-run for {case}")
            values=decode(row["values"])
            frames=json.loads(row["frames"])
            if not isinstance(frames,list) or not all(type(x) is int and x>=0 for x in frames):
                raise ValueError("Expected a sequence of frame times")
            validate(case,path.stem,values,frames)
            if case=="keys" and (len(frames)!=67 or sum(frames)!=values["all_67_ns"]):
                raise ValueError("Incomplete rendered action sequence")
            if "viewport_us" in values:
                if case.startswith("walk_"):
                    if values["covered"]!=values["entries"] or values["missing_cells"] or values["shown_cells"]<values["covered"]:
                        raise ValueError(f"Incomplete walk {case}")
                elif len(frames)!=120 or sorted(frames)[113]!=values["scroll_p95_us"]:
                    raise ValueError(f"Incomplete scroll {case}")
                if values["failed"] or values["fallback"] or values["shown"]!=values["visible"]:
                    raise ValueError(f"Blank thumbnails in {case}")
            if "opportunities" in values:
                for key in ["at_input","before_next"]:
                    if not 0<=values[key]<=values["opportunities"]:
                        raise ValueError(f"Bad frame coverage {case}")
                    values[key+"_pct"]=100*values[key]/values["opportunities"]
                values["mean_interval_us"]=values["motion_us"]/120
            if "scroll_us" in values and values.get("frames")==120:
                values["mean_scroll_us"]=values["scroll_us"]/120
            data[case][trial,label]=values
    for case in cases:
        if len(data[case])!=2*(warm+n):
            raise ValueError(f"Incomplete measurements in {path.name}, {case}")
    return data,hashes


def summary(sets):
    rows=[]
    for group,case,obs in sets:
        metrics=sorted({key for item in obs.values() for key in item})
        for metric in metrics:
            numbers=[]
            for label in ("old","new"):
                xs=sorted(v[metric] for (index,name),v in obs.items()
                          if index>0 and name==label and metric in v)
                numbers.append([len(xs),median(xs),xs[ceil(len(xs)*.95)-1],min(xs),max(xs)] if xs else [0,None,None,None,None])
            if not any(x[0] for x in numbers):
                continue
            rows.append([group,case,metric,*numbers[0],*numbers[1]])
    return rows


def pair_details(sets, rows):
    """Align the chart's trial strip with summary rows without recording paths."""
    cases = {(group,case):samples for group,case,samples in sets}
    offsets = {(g,c): i%2 for g,names,*_ in PLAN for i,c in enumerate(names.split())}
    charts=[]
    for group,case,metric,*_ in rows:
        samples = cases[group,case]
        indices = sorted({i for i,label in samples if i>0})
        pairs = [[samples[i,label].get(metric) for label in ("old","new")] for i in indices]
        charts.append([offsets[group,case],pairs])
    return charts


def summary_bytes(rows):
    out=io.StringIO(newline="")
    summary_file=csv.writer(out)
    summary_file.writerow(["group","case","metric",*(f"{label}_{key}" for label in ("old","new") for key in ("n","median","p95","min","max"))])
    summary_file.writerows(rows)
    return out.getvalue().encode("utf-8")


REPEATED = ("media","sizes")


def repeat_media(directory, bundle, metadata):
    """Keep the repeat alongside the primary comparison without pooling samples."""
    if not (directory/"repeat").exists():
        if "repeat" in metadata:
            raise ValueError("Missing second media run")
        return None
    sets = []
    runs = warmups = 0
    for group,names,n,warm in PLAN:
        if group not in REPEATED:
            continue
        name = f"repeat/{group}.csv"
        path = directory/name
        data,hashes = rows_for(path,names.split(),n,warm)
        if hashes != metadata["binary_hashes"].get(group):
            raise ValueError(f"{group} was repeated with different executables")
        content = path.read_bytes()
        if content == bundle[f"raw/{group}.csv"]:
            raise ValueError("Expected an independent media run")
        bundle[name] = content
        for case in names.split():
            sets.append((group,case,data[case]))
            runs += n*2
            warmups += warm*2
    info = dict(workloads=len(sets),measured_processes=runs,warmup_processes=warmups)
    if metadata.setdefault("repeat",info) != info:
        raise ValueError("Inconsistent repeat metadata")
    rows = summary(sets)
    bundle["repeat/summary.csv"] = summary_bytes(rows)
    return dict(rows=rows,charts=pair_details(sets,rows))


def windows_icons(directory, bundle, metadata):
    name = "windows-icons.csv"
    if not (directory/name).exists():
        if "windows_icons" in metadata:
            raise ValueError("Missing Windows icon results")
        return None
    from icon_library import summarize
    data = (directory/name).read_bytes()
    result = summarize(data,metadata["executables"]["new"])
    if metadata.setdefault("windows_icons",result) != result:
        raise ValueError("Inconsistent icon statistics")
    bundle[name] = data
    return result


def generate(directory, output, partial=False):
    metadata=json.loads((directory/"metadata.json").read_text(encoding="utf-8"))
    quick=metadata.get("quick",False)
    if quick and not partial:
        raise ValueError("Quick runs require --partial")
    sets=[]
    bundle={}
    digests={}
    runs=0
    for group,case_list,n,warm in PLAN:
        path=directory/"raw"/f"{group}.csv"
        if partial and not path.with_suffix(".summary.csv").exists():
            continue
        if quick:
            n,warm=1,0
        data,hashes=rows_for(path,case_list.split(),n,warm)
        digests[group]=hashes
        bundle["raw/"+path.name]=path.read_bytes()
        for case in case_list.split():
            sets.append((group,case,data[case]))
            runs+=n*2
    if not sets:
        raise ValueError("No complete suites")
    for group in ("desktop","idle","media","sizes","pages","library","ultra"):
        for pair in digests.get(group,{}).values():
            if pair!=metadata["executables"]:
                raise ValueError(f"Unexpected release binary in {group}")
    metadata.update(partial=partial,measured_processes=runs,workloads=len(sets),binary_hashes=digests)
    sessions=collect(directory,bundle,metadata)
    keyboard=collect_keyboard(directory,bundle,metadata)
    rows=summary(sets)
    bundle["summary.csv"]=summary_bytes(rows)
    repeat=repeat_media(directory,bundle,metadata)
    icons=windows_icons(directory,bundle,metadata)
    bundle["metadata.json"]=(json.dumps(metadata,indent=2,ensure_ascii=False)+"\n").encode("utf-8")
    # The 0.2.0 templates keep the original Vena brand so check_report can
    # reproduce the published historical archive byte for byte.
    bundle["README.md"]=(HERE/"report_readme.md").read_bytes()
    source=(HERE/"report.html").read_text(encoding="utf-8")
    payload=json.dumps(dict(rows=rows,charts=pair_details(sets,rows),sessions=sessions,keyboard=keyboard,
                              repeat=repeat,icons=icons,
                              meta={k:v for k,v in metadata.items() if k!="binary_hashes"}),
                       ensure_ascii=False,separators=(",",":"),allow_nan=False).replace("<","\\u003c")
    if source.count("/* DATA */")!=1:
        raise ValueError("Missing report template token")
    html=source.replace("/* DATA */",payload)
    bundle["report.html"]=html.encode("utf-8")
    output.parent.mkdir(exist_ok=True,parents=True)
    for name,value in bundle.items():
        if re.search(rb"(?i)([a-z]:[\\/]+(users|documents)|/users/|/home/|\.t3[/\\])",value):
            raise ValueError(f"Possible local path in {name}")
    with zipfile.ZipFile(output,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=9) as archive:
        for name,value in sorted(bundle.items()):
            # Repack the same measurements byte for byte with the same Python/zlib.
            info=zipfile.ZipInfo(name)
            info.create_system=3
            info.external_attr=0o100644 << 16
            archive.writestr(info,value,compress_type=zipfile.ZIP_DEFLATED,compresslevel=9)
    with zipfile.ZipFile(output) as archive:
        if archive.testzip() is not None:
            raise ValueError("Archive failed integrity test")
    for name in ("summary.csv","report.html"):
        (directory/name).write_bytes(bundle[name])
    print(f"{len(sets)} workloads, {runs} measured runs, {len(rows)} metrics")
    print(output.name,output.stat().st_size,"bytes",sha256(output.read_bytes()).hexdigest())


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--partial",action="store_true",help="Review completed suites while other trials run")
    opts=parser.parse_args()
    generate(opts.directory,opts.output,opts.partial)
