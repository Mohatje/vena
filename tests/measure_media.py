"""Profile a new hidden window or a fixed-size offscreen 4K surface. Needs psutil."""
import argparse
import csv
import math
from pathlib import Path
import re
from statistics import median
import subprocess
import threading
import time

import psutil


def profile(exe, folder, walk, software, trace, start=False, resolution=(1200,750)):
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    mode = "--bench-media-start" if start else "--bench-media"
    fixed = resolution == (3840, 2160)
    args = [exe, *(["--software"] if software else []), *(["--fixed-viewport"] if fixed else []),
            "--width",str(resolution[0]),"--height",str(resolution[1]),
            "--bench-library" if walk else mode, folder]
    started = time.monotonic()
    with subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          creationflags=flags) as app:
        process = psutil.Process(app.pid)
        samples = []
        end = threading.Event()

        def sample():
            try:
                while not end.is_set():
                    info = process.memory_info()
                    handles = process.num_handles() if hasattr(process, "num_handles") else 0
                    cpu = process.cpu_times()
                    samples.append((round((time.monotonic()-started)*1000), info.rss,
                                    getattr(info, "private", 0), getattr(info, "peak_wset", 0),
                                    handles, round((cpu.user+cpu.system)*1000)))
                    end.wait(0.1 if walk else 0.02)
            except (OSError, psutil.Error):
                pass

        ticker = threading.Thread(target=sample, daemon=True)
        ticker.start()
        try:
            stdout, _ = app.communicate(timeout=3650 if walk else 90)
        except subprocess.TimeoutExpired:
            app.kill()
            app.communicate()
            raise
        finally:
            end.set()
            ticker.join()
        wall_ms = int((time.monotonic()-started)*1000)
    output = stdout.decode("utf-8", "replace")
    if app.returncode != 0:
        raise RuntimeError(f"Harepath exited with {app.returncode}\n{output}")
    raw = {}
    progress = []
    samples_us = []
    for line in output.splitlines():
        if line.startswith("scroll_samples_us "):
            samples_us = list(map(int,line.split()[1:]))
            continue
        fields = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}
        if "batch" in fields:
            progress.append(fields)
        else:
            raw.update(fields)
    if trace:
        with trace.with_suffix(".samples.csv").open("w", newline="") as out:
            writer = csv.writer(out)
            writer.writerow(["wall_ms", "rss", "private", "peak_wset", "handles", "cpu_ms"])
            writer.writerows(samples)
        trace.with_suffix(".log").write_text(output, encoding="utf-8")
    assert samples, output
    # Never label a desktop-clamped surface with the requested dimensions.
    actual = raw.get("view_width", resolution[0]), raw.get("view_height", resolution[1])
    if actual != resolution:
        raise AssertionError(f"Requested {resolution}, rendered {actual}")
    raw.update(window_width=actual[0], window_height=actual[1], wall_ms=wall_ms, peak_rss=max(max(s[1], s[3]) for s in samples),
               peak_private=max(s[2] for s in samples), peak_handles=max(s[4] for s in samples),
               cpu_ms=max(s[5] for s in samples))
    assert raw["shown"] + raw["failed"] == raw["visible"], output
    if walk:
        assert raw["last"] == raw["entries"] and raw["pages"] > 0, output
        assert all(b["top"] > a["top"] for a, b in zip(progress, progress[1:])), output
    else:
        assert raw["frames"] == len(samples_us) == 120 and raw["extra_decodes"] == 0, output
        assert raw["scroll_p95_us"] == sorted(samples_us)[113]
    return raw,samples_us


def run(options):
    path = options.csv
    path.parent.mkdir(parents=True, exist_ok=True)
    records = []
    scroll = []
    with path.open("w", newline="") as out:
        for i in range(options.runs):
            data,frames = profile(options.exe.resolve(), options.folder.resolve(), options.walk,
                                  options.software, path if options.trace and i == 0 else None, options.start,
                                  (3840,2160) if options.uhd else (1200,750))
            scroll.extend((i+1, j+1, us) for j,us in enumerate(frames))
            if options.strict:
                assert data["fallback"] == data.get("missing_cells", 0) == 0, data
                assert data["visible"] == min(data["entries"], 675 if options.uhd else 48), data
                if options.walk:
                    assert data["decoded"] + data.get("disk_hits", 0) >= data["entries"], data
                    assert data["covered"] == data["entries"] and data["shown_cells"] >= data["entries"], data
            if i == 0:
                writer = csv.DictWriter(out, fieldnames=["run", *data])
                writer.writeheader()
            writer.writerow(dict(run=i+1, **data))
            out.flush()
            records.append(data)
    if scroll:
        with path.with_suffix(".frames.csv").open("w", newline="") as out:
            writer=csv.writer(out)
            writer.writerow(["run","event","scroll_us"])
            writer.writerows(scroll)
    for k in ("first_rows_us", "first_picture_us", "sorted_us", "viewport_us", "cached_us",
              "scroll_p95_us", "settle_us", "elapsed_us", "peak_rss", "peak_private", "peak_handles"):
        if k in data:
            values = sorted(r[k] for r in records)
            print(k, "median", median(values), "p95", values[math.ceil(0.95 * len(values))-1],
                  "worst", values[-1])
    print("first run", records[0])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--csv", type=Path, required=True)
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument("--walk", action="store_true", help="finish each page before scrolling")
    mode.add_argument("--start", action="store_true", help="start directly in the requested grid and include initialization")
    parser.add_argument("--trace", action="store_true", help="save the first run's memory trace and log")
    parser.add_argument("--strict", action="store_true", help="expect all entries to be supported media")
    parser.add_argument("--uhd", action="store_true", help="measure an exact 3840 × 2160 offscreen surface with preview")
    parser.add_argument("--runs", type=int, default=1)
    parser.add_argument("--software", action="store_true")
    options = parser.parse_args()
    if options.runs < 1:
        parser.error("--runs must be positive")
    run(options)
