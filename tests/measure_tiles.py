"""Time the square-output worker probe. No UI, initial listing or GPU readback.

Each run starts a separate process. --save uses a fresh temporary directory
for run 1 and shares only that directory with subsequent runs. --stream
keeps up to 48 requests outstanding and records groups of completions.
Those groups can be out of order and do not describe visible pages.
"""
import argparse
import csv
from hashlib import sha256
import math
import os
from pathlib import Path
from statistics import median
import subprocess
import tempfile
import time


def measure(app, folder, size, workers, cache, stream=False):
    start = time.perf_counter_ns()
    run = subprocess.run(
        [app, folder, str(size), str(workers)], capture_output=True,
        env={**os.environ, "HAREPATH_BENCH_CACHE": str(cache) if cache else "off",
             "HAREPATH_BENCH_STREAM": "1" if stream else "0"},
        creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), timeout=3600,
    )
    wall = (time.perf_counter_ns() - start) // 1000
    text = (run.stdout + run.stderr).decode("utf-8", "replace")
    if run.returncode:
        raise RuntimeError(f"Tiles probe exited with {run.returncode}\n{text[-1000:]}")
    if ("stream,1" in text.splitlines()) != stream:
        raise ValueError("Rebuild the tiles probe for the requested queue mode")
    previous = 0
    pages = []
    fields = {}
    for line in text.splitlines():
        key, *values = line.split(",")
        if key == "page":
            index, elapsed = map(int, values)
            if index != len(pages) or elapsed < previous:
                raise ValueError(f"Out-of-order page {line}")
            pages.append(elapsed - previous)
            previous = elapsed
        elif key in ("result", "index", "saved"):
            fields[key] = list(map(int, values))
    count, ok, misses, pixels, offsize, first, total, _, _, _ = fields["result"]
    written, hits = fields["saved"]
    setup, close = fields["index"]
    if (len(pages) != math.ceil(count / 48) or ok + misses != count or total != previous
            or hits + written > ok or not cache and (hits or written)):
        raise ValueError("Incomplete or inconsistent worker results")
    full = sorted(pages[:count // 48])
    disk = sum(p.stat().st_size for p in cache.iterdir()) if cache else 0
    results = dict(
        count=count, ok=ok, missing=misses, offsize=offsize, pixels=pixels,
        hits=hits, written=written, bytes_on_disk=disk, first_us=first,
        first_page_us=pages[0], p95_full_page_us=full[math.ceil(.95*len(full))-1] if full else "",
        max_page_us=max(pages), pages=len(pages), elapsed_us=total,
        open_index_us=setup, close_index_us=close, process_us=wall,
    )
    if stream:
        return {key.replace("page", "group"): value for key, value in results.items()}
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path, help="Build with tests/build_probe.py tiles")
    parser.add_argument("folder", type=Path, help="Use a flat folder of media")
    parser.add_argument("--workers", type=int, default=min(4, os.cpu_count() or 1))
    parser.add_argument("--size", type=int, default=96, help="Bounding box edge in pixels")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--save", action="store_true", help="Save generated thumbnails between runs")
    parser.add_argument("--stream", action="store_true", help="Refill a slot after each result instead of waiting for a full page")
    parser.add_argument("--strict", action="store_true", help="Require a full set at the requested edge")
    parser.add_argument("--csv", required=True, type=Path)
    args = parser.parse_args()
    if not (1 <= args.workers <= 14 and 1 <= args.size <= 512 and args.runs > 0):
        parser.error("Use 1–14 workers, a 1–512 px edge and one or more runs")
    app = args.app.resolve(strict=True)
    folder = args.folder.resolve(strict=True)
    digest = sha256(app.read_bytes()).hexdigest()
    if args.csv.resolve().parent == folder:
        parser.error("Keep the CSV outside the media folder")
    args.csv.parent.mkdir(parents=True, exist_ok=True)
    groups = {}
    with args.csv.open("x", newline="") as out, tempfile.TemporaryDirectory(prefix="harepath-tiles-") as tmp:
        for index in range(1, args.runs+1):
            values = measure(app, folder, args.size, args.workers, Path(tmp) if args.save else None, args.stream)
            mode = "off" if not args.save else ("empty" if index == 1 else "repeat")
            if index == 1 and values["hits"]:
                raise RuntimeError("Unexpected cache hit on first visit")
            record = dict(run=index, mode=mode, schedule="stream" if args.stream else "pages",
                          sha256=digest, workers=args.workers, edge=args.size, **values)
            if index == 1:
                table = csv.DictWriter(out, fieldnames=list(record))
                table.writeheader()
            table.writerow(record)
            out.flush()
            if args.strict and (values["missing"] or values["offsize"]):
                raise ValueError(f"Check file sizes and formats in {args.csv}")
            groups.setdefault(mode, []).append(values["elapsed_us"])
            print(f"{index}  {mode}  {values['ok']}/{values['count']}  {values['hits']} saved hits  "
                  f"{values['elapsed_us']/1000:.3f} ms", flush=True)
    for mode, times in groups.items():
        print(f"{mode} median of {len(times)} runs  {median(times)/1000:.3f} ms")


if __name__ == "__main__":
    main()
