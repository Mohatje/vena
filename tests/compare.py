"""Repeat the 0.1.1 vs 0.2.0 Windows experiment with previously generated inputs."""
import argparse
from datetime import datetime, timezone
from hashlib import sha256
from importlib.metadata import PackageNotFoundError, version
import json
import platform
from pathlib import Path
import os
import subprocess
import sys

from build_probe import build

# Group name, cases, measured rounds, warm-up rounds. Always alternate builds.
PLAN = [
    ("models", "model1 model100 model_media tree listing", 30, 1),
    ("actions", "keys", 30, 1),
    ("operations", "operations", 24, 1),
    ("motion0", "mixed grid4k clips films", 12, 1),
    ("motion16", "mixed grid4k clips films", 10, 1),
    ("desktop", "start1 start100 open1 open100 scan1 scan100 scroll1 scroll100 scroll4k start_warp open_warp scroll_warp", 24, 1),
    ("idle", "idle1 idle100 idle_warp", 5, 0),
    ("media", "mixed launch grid4k camera screens uhd space clips videos warp films", 20, 1),
    ("sizes", "subset100 subset1000 subset10000", 12, 1),
    ("pages", "walk_camera walk_space walk_screens walk_uhd walk_videos walk_subset1000 walk_subset10000", 7, 1),
    ("library", "walk_mixed walk_clips", 5, 0),
    ("ultra", "films4k walk_films", 7, 1),
    ("edits", "changes1 changes50", 6, 0),
    ("fill", "fill_mixed fill_grid4k fill_camera fill_screens fill_uhd fill_space fill_clips fill_films4k", 20, 1),
]
PROBES = {"explorer":"", "interactive":"-keys", "operations":"-ops", "listing":"-listing", "edits":"-edits", "fill":"-fill"}
HERE = Path(__file__).resolve().parent


def describe(out, files, quick):
    """Keep local paths, login names and machine identifiers out of reports."""
    record = out/"metadata.json"
    hashes = {label: sha256(exe.read_bytes()).hexdigest() for label,exe in files.items()}
    if record.exists():
        previous = json.loads(record.read_text(encoding="utf-8"))
        if previous.get("executables") != hashes or previous.get("quick",False) != quick:
            raise SystemExit("Use a new report directory for different builds or a different trial plan")
        return
    packages = {"python":platform.python_version()}
    for package in ("psutil","Pillow","numpy","imageio-ffmpeg"):
        try:
            packages[package] = version(package)
        except PackageNotFoundError:
            pass
    metadata = {
        "tested_utc": datetime.now(timezone.utc).date().isoformat(),
        "platform": f"{platform.system()} {platform.version()} {platform.machine()}",
        "cpu": f"{os.cpu_count()} logical processors",
        "environment":{"BLOOD_THREADS":"16"},
        "tools":packages,
        "executables":hashes,
        "quick":quick,
    }
    out.mkdir(exist_ok=True,parents=True)
    with record.open("x", encoding="utf-8") as file:
        json.dump(metadata,file,indent=2)
        file.write("\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--old",type=Path,required=True,help="Previous release binary")
    parser.add_argument("--new",type=Path,required=True,help="Candidate binary")
    parser.add_argument("--old-source",type=Path,required=True,help="Previous release ZIP or folder")
    parser.add_argument("--new-source",type=Path,default=HERE.parent)
    parser.add_argument("--output",type=Path,required=True,help="A new report directory")
    parser.add_argument("--suites",nargs="+",choices=[s[0] for s in PLAN])
    parser.add_argument("--quick",action="store_true",help="Run one measured round in each selected suite")
    opts = parser.parse_args()
    if sys.platform!="win32":
        raise SystemExit("The full paired suite includes Windows-specific graphics and file operations")
    selected = opts.suites or [s[0] for s in PLAN]
    probes = opts.output.resolve()/"probes"
    raw = opts.output.resolve()/"raw"
    if any((raw/(name+".csv")).exists() for name in selected):
        raise SystemExit("Use a new report directory or select unfinished suites")
    files = {"old":opts.old.resolve(),"new":opts.new.resolve()}
    describe(opts.output, files, opts.quick)
    probe_kinds = {"models":["explorer","listing"],"actions":["interactive"],"operations":["operations"],"edits":["edits"],"fill":["fill"]}
    for label,source in (("old",opts.old_source),("new",opts.new_source)):
        for group in selected:
            for probe in probe_kinds.get(group,[]):
                build(source.resolve(),probe,probes/f"{label}{PROBES[probe]}.exe")
            if group.startswith("motion"):
                interval=int(group[6:])
                build(source.resolve(),"motion",probes/f"{label}-pace{interval}.exe",interval)
    env = dict(os.environ,BLOOD_THREADS="16")
    env.pop("BLOOD_UI_FORCE_WARP",None)
    env.pop("HAREPATH_TEST",None)
    for name,cases,n,warm in PLAN:
        if name not in selected:
            continue
        command=[sys.executable,HERE/"paired.py","--probes",probes]
        for label,exe in files.items():
            if name.startswith("motion"):
                exe=probes/f"{label}-pace{name[6:]}.exe"
            command.extend(["--build",f"{label}={exe}"])
        subprocess.run([*command,"--cases",*cases.split(),"--rounds",str(1 if opts.quick else n),
                        "--warmup",str(0 if opts.quick else warm),"--output",raw/f"{name}.csv"],
                       env=env,check=True)
    # A shorter exploratory run stays clearly distinct from a full comparison.
    args = [sys.executable,HERE/"report.py",opts.output,opts.output/"comparison.zip"]
    if len(set(selected))!=len(PLAN) or opts.quick:
        args.append("--partial")
    subprocess.run(args,check=True)


if __name__=="__main__":
    main()
