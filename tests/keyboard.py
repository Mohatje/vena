"""Measure Harepath's new Vim navigation separately from the paired release timings."""
import argparse
import csv
from hashlib import sha256
import io
from math import ceil
import os
from pathlib import Path
import re
from statistics import median

ROOT = Path(__file__).resolve().parents[1]
NAME = "keyboard.csv"
FIELDS = ["probe", "entries", "round", "action", "ns", "sha256"]
MODEL = ["jump_last", "find_t", "extend_est_and_accept", "next_per_key"]
WINDOW = ["prefix", "jump_t", "home", "slash", "t", "e", "s", "last_t",
          "accept", "next", "previous", "clear", "reset"]
WARMUP = 2
ROUNDS = 31


def series():
    for n in (1000, 100000, 1000000):
        yield "names", n, MODEL
    yield "find", 100000, WINDOW


def parse(content):
    reader = csv.DictReader(io.StringIO(content.decode("ascii")))
    if reader.fieldnames != FIELDS:
        raise ValueError("Unexpected columns for keyboard measurements")
    summaries, binaries = [], {}
    for probe, size, keys in series():
        samples = {key: [] for key in keys}
        for i in range(WARMUP + ROUNDS):
            for key in keys:
                r = next(reader, None)
                if (not r or len(r) != len(FIELDS)
                        or (r["probe"], r["entries"], r["round"], r["action"]) != (probe, str(size), str(i), key)
                        or not re.fullmatch(r"[1-9][0-9]{0,15}", r["ns"] or "")
                        or not re.fullmatch(r"[0-9a-f]{64}", r["sha256"] or "")
                        or binaries.setdefault(probe, r["sha256"]) != r["sha256"]):
                    raise ValueError(f"Invalid keyboard record at {probe}, {size}, {i}, {key}")
                if i >= WARMUP:
                    samples[key].append(int(r["ns"]))
        for key, times in samples.items():
            summaries.append([probe, size, key, median(times), sorted(times)[ceil(ROUNDS*.95)-1]])
    if next(reader, None) is not None or len(set(binaries.values())) != 2:
        raise ValueError("Unexpected keyboard measurements")
    return summaries, dict(executables=binaries, warmup=WARMUP, rounds=ROUNDS)


def collect_keyboard(directory, bundle, metadata):
    path = directory/NAME
    if not path.exists():
        if "keyboard" in metadata:
            raise ValueError("Missing keyboard samples")
        return None
    content = path.read_bytes()
    readings, info = parse(content)
    if metadata.setdefault("keyboard", info) != info:
        raise ValueError("Inconsistent keyboard metadata")
    bundle[NAME] = content
    return readings


def measure(source, directory):
    from build_probe import build
    from paired import FIXTURES, run
    if not (FIXTURES/"100000").is_dir():
        raise SystemExit("Create the test directory first with python tests/fixtures.py --large")
    directory.mkdir(exist_ok=True, parents=True)
    target = directory/NAME
    if target.exists():
        raise SystemExit(f"{target} already exists. Select a new output directory.")
    os.environ["BLOOD_THREADS"] = "16"
    for var in ("HAREPATH_TEST", "BLOOD_UI_FORCE_WARP"):
        os.environ.pop(var, None)
    data = io.StringIO(newline="")
    out = csv.writer(data)
    out.writerow(FIELDS)
    for probe in ("names", "find"):
        exe = directory/"keyboard"/(probe + (".exe" if os.name == "nt" else ""))
        build(source, probe, exe)
        digest = sha256(exe.read_bytes()).hexdigest()
        if probe == "names":
            log, _ = run(exe, [])
            header = "entries,round,jump_last_ns"
            for row in csv.DictReader(io.StringIO(log[log.index(header):])):
                for key in MODEL:
                    out.writerow([probe, row["entries"], row["round"], key, row[key+"_ns"], digest])
        else:
            log, _ = run(exe, ["--bench-navigation", FIXTURES/"100000"])
            header = "round,key,elapsed_ns"
            for row in csv.DictReader(io.StringIO(log[log.index(header):])):
                if row["rows"] != "100000":
                    raise ValueError("Find removed rows")
                out.writerow([probe, row["rows"], row["round"], row["key"], row["elapsed_ns"], digest])
    content = data.getvalue().encode("ascii")
    summaries, _ = parse(content)
    with target.open("xb") as file:
        file.write(content)
    for name, size, action, p50, p95 in summaries:
        print(f"{name:6s} {size:7d} {action:22s} median {p50/1e6:.6f} ms  p95 {p95/1e6:.6f} ms")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    measure(args.source.resolve(), args.output.resolve())
