"""Time the Windows icon path in the unmodified Harepath executable."""
import argparse
import csv
from hashlib import sha256
import io
import os
from pathlib import Path
import re
from statistics import median
import tempfile

from smoke import ROOT, run

# One executable, shortcut and .ico shared by hard links. Only the paths differ.
SETS = 675
ROUNDS = 11
LAYOUTS = [(1200, 750, 48), (3840, 2160, 675)]
KEYS = ["entries", "visible", "shown", "first_rows_us", "first_picture_us", "viewport_us",
        "elapsed_us", "pages", "covered", "shown_cells", "decoded", "missing_cells", "failed",
        "fallback", "slots", "cached_bytes"]


def validate(fields):
    n = fields["visible"]
    if not (fields["entries"] == fields["covered"] == 3*SETS
            and fields["pages"] == (3*SETS+n-1)//n
            and fields["shown"] == n
            and fields["pages"]*n >= fields["shown_cells"] >= fields["decoded"] >= 3*SETS
            and fields["missing_cells"] == fields["fallback"] == fields["failed"] == 0
            and 0 < fields["first_rows_us"] <= fields["first_picture_us"]
            <= fields["viewport_us"] <= fields["elapsed_us"]):
        raise ValueError(f"Incomplete Windows icon pass {fields}")


def summarize(content, digest):
    reader = csv.DictReader(io.StringIO(content.decode("ascii")))
    if reader.fieldnames != ["sha256","trial","width","height",*KEYS]:
        raise ValueError("Unexpected icon columns")
    results = {w:[] for w,_,_ in LAYOUTS}
    for i in range(ROUNDS+1):
        for w,h,n in (reversed(LAYOUTS) if i%2 else LAYOUTS):
            record = next(reader, None)
            if (not record or None in record or record.pop("sha256") != digest
                    or any(v is None or not re.fullmatch(r"[0-9]{1,14}", v)
                           for v in record.values())):
                raise ValueError("Invalid Windows icon data")
            r = {k:int(v) for k,v in record.items()}
            if (r["trial"],r["width"],r["height"],r["visible"]) != (i,w,h,n):
                raise ValueError("Incorrect Windows icon trial order")
            validate(r)
            if i:
                results[w].append(r)
    if next(reader, None) is not None:
        raise ValueError("Unexpected additional icon results")
    return [dict(width=w, height=h, visible=n, trials=ROUNDS, entries=3*SETS,
                 **{k:median(r[k] for r in results[w])
                    for k in ("first_picture_us","viewport_us","elapsed_us")})
            for w,h,n in LAYOUTS]


def measure(exe, output):
    from icon_render import fixtures

    if os.name != "nt":
        raise SystemExit("Use Windows with hard link support")
    if output.exists():
        raise SystemExit("Choose a new CSV file")
    exe = exe.resolve()
    digest = sha256(exe.read_bytes()).hexdigest()
    for key in ("BLOOD_UI_FORCE_WARP", "HAREPATH_TEST"):
        os.environ.pop(key, None)
    (ROOT/"out").mkdir(exist_ok=True)
    records = []
    with tempfile.TemporaryDirectory(dir=ROOT/"out", prefix="art-") as tmp:
        seed, folder = Path(tmp)/"Seed", Path(tmp)/"Apps"
        fixtures(seed, exe)
        folder.mkdir()
        for i in range(SETS):
            for name in ("01 AppLauncher.exe", "02 Play game.lnk", "03 Harepath.ico"):
                os.link(seed/name, folder/f"{i:04d} {name}")
        for i in range(ROUNDS+1):
            for width, height, count in (reversed(LAYOUTS) if i%2 else LAYOUTS):
                log = run(exe, "--bench-library", "--fixed-viewport", "--width", str(width), "--height", str(height),
                          folder, threads=16)
                v = {k:int(t) for k,t in re.findall(r"(\w+)=(\d+)", log)}
                if v["last"] != 3*SETS or v["visible"] != count:
                    raise RuntimeError(log)
                validate(v)
                records.append(dict(sha256=digest, trial=i, width=width, height=height,
                                    **{k:v[k] for k in KEYS}))

    output.parent.mkdir(exist_ok=True, parents=True)
    with output.open("x", encoding="ascii", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=records[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)
    for r in summarize(output.read_bytes(), digest):
        print(f"{r['width']} x {r['height']}: first {r['first_picture_us']/1000:.2f} ms, "
              f"{r['visible']} icons {r['viewport_us']/1000:.2f} ms, "
              f"all {r['entries']} icons {r['elapsed_us']/1000:.2f} ms")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    measure(args.executable, args.output)
