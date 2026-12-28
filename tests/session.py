"""Sample a single long-lived Harepath window using only generated test data."""
import argparse
import csv
from hashlib import sha256
import os
from pathlib import Path
from statistics import median
import subprocess
import sys
import tempfile
from threading import Timer

import psutil

import build_probe
from interaction import gpu_bytes
from session_data import COLUMNS, FIELDS, parse_records

ROOT = Path(__file__).resolve().parents[1]


def session(app, rounds):
    """Stop at a comparable point after every round with the media tab closed."""
    executable = sha256(app.read_bytes()).hexdigest()
    commands = 0
    count = 0
    recent = []
    env = dict(os.environ, BLOOD_THREADS="16")
    env.pop("BLOOD_UI_FORCE_WARP", None)
    env.pop("HAREPATH_TEST", None)
    args = [app, "--bench-navigation", ROOT/".local/fixtures/100000"]
    with subprocess.Popen(args, cwd=ROOT, env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW) as child:
        sample = psutil.Process(child.pid)
        timer = Timer(90+rounds*15, child.kill)
        timer.start()
        try:
            for data in child.stdout:
                line = data.decode("utf-8", "replace").strip()
                recent = recent[-8:]+[line]
                if line.startswith("readback,"):
                    commands += 1
                    if int(line.split(",")[1]) != commands:
                        raise ValueError(f"Incorrect input order in round {count+1}")
                if not line.startswith("session,"):
                    continue
                count += 1
                values = dict(zip(FIELDS, map(int, line.split(",")[1:]), strict=True))
                expected = 1000 if count%16 == 0 else 20000 if count%4 == 0 else 50000
                if commands != 67 or values["round"] != count or values["entries"] != expected:
                    raise ValueError(line)
                if values["readbacks"] < count*101 or values["slots"] > 512:
                    raise ValueError(line)
                commands = 0
                mem = sample.memory_info()
                yield dict(sha256=executable, **values, rss_bytes=mem.rss, private_bytes=mem.private,
                           handles=sample.num_handles(), threads=sample.num_threads(),
                           **gpu_bytes(sample.pid))
            if child.wait() or count != rounds:
                raise RuntimeError(f"Stopped after {count} of {rounds} rounds\n"+"\n".join(recent))
        finally:
            timer.cancel()
            if child.poll() is None:
                child.kill()
                child.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT)
    parser.add_argument("--output", type=Path, required=True, help="A new CSV file")
    parser.add_argument("--rounds", type=int, default=128)
    args = parser.parse_args()
    if sys.platform != "win32" or not 1 <= args.rounds <= 1024:
        parser.error("Use Windows and 1 to 1024 rounds")
    for folder in ("100000", "media-50000/Library", "clips-20000/Library", "uhd-1000/Library"):
        if not (ROOT/".local/fixtures"/folder).is_dir():
            parser.error(f"Generate {folder} before testing")
    if args.output.exists():
        parser.error("Choose a new CSV file")
    args.output.parent.mkdir(exist_ok=True, parents=True)
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/"out", prefix="session-") as temp:
        probe = Path(temp)/"session.exe"
        build_probe.build(args.source.resolve(), "session", probe, rounds=args.rounds)
        with args.output.open("x", encoding="utf-8", newline="") as out:
            writer = csv.DictWriter(out, COLUMNS)
            writer.writeheader()
            block = []
            for row in session(probe, args.rounds):
                writer.writerow(row)
                out.flush()
                block.append(row)
                if row["round"]%16 == 0 or row["round"] == args.rounds:
                    mib = median(r["private_bytes"] for r in block)/1048576
                    print(f"Through round {row['round']}, median private memory in the last "
                          f"{len(block)} rounds {mib:.1f} MiB, total readbacks {row['readbacks']}", flush=True)
                    block.clear()
    parse_records(args.output.read_bytes())


if __name__ == "__main__":
    main()
