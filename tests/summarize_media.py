"""Validate and summarize media-grid-*.csv from measure_media.py.

Durations in the output use milliseconds except for explicit 'seconds' fields.
Rates use files per second. Memory fields use MiB. Timing, memory and rate
triples are [median, p95, maximum]. Counter triples are [median, min, max].
The wheel percentiles pool individual rendered frames across all runs.
"""
import argparse
import csv
import json
import math
from pathlib import Path
from statistics import median


def distribution(values, divisor=1000):
    v = sorted(values)
    return [round(x/divisor, 4) for x in (median(v), v[math.ceil(0.95*len(v))-1], v[-1])]


def rows(path):
    with path.open(newline="", encoding="utf-8") as file:
        data = [{k: int(v) for k, v in row.items()} for row in csv.DictReader(file)]
    if not data:
        raise ValueError(f"No records in {path}")
    return data


def summarize(path):
    data = rows(path)
    if [r["run"] for r in data] != list(range(1, len(data)+1)):
        raise ValueError(f"Missing runs in {path}")
    summary = {"n": len(data)}
    for key in ("entries", "shown", "failed", "fallback", "extra_decodes", "extra_uploads",
                "reused", "first_decodes", "pages", "covered", "shown_cells", "missing_cells",
                "decoded", "videos", "slots", "evicted", "uploads", "peak_handles"):
        if key in data[0]:
            counts = [r[key] for r in data]
            summary[key] = [median(counts), min(counts), max(counts)]
    for key in ("first_rows", "first_picture", "sorted", "viewport", "elapsed", "cached",
                "settle", "scroll_p95", "video"):
        if key+"_us" in data[0]:
            summary[key] = distribution(r[key+"_us"] for r in data)
    for key in ("peak_rss", "peak_private", "cached_bytes"):
        summary[key] = distribution((r[key] for r in data), 1048576)
    if "pages" in data[0]:
        if any(r["entries"] != r["covered"] or r["last"] != r["entries"] for r in data):
            raise ValueError(f"Incomplete walk in {path}")
        summary["seconds"] = [round(r["elapsed_us"]/1e6, 3) for r in data]
        summary["rate"] = distribution((r["entries"]*1e6/r["elapsed_us"] for r in data), 1)
    else:
        frames = rows(path.with_suffix(".frames.csv"))
        if len(frames) != len(data)*120:
            raise ValueError(f"Incomplete frame set in {path}")
        for i, record in enumerate(data):
            group = frames[i*120:(i+1)*120]
            us = sorted(r["scroll_us"] for r in group)
            if (any(r["run"] != i+1 or r["event"] != j+1 for j, r in enumerate(group)) or
                    record["frames"] != len(group) or record["scroll_p95_us"] != us[113] or
                    record["worst_us"] != us[-1] or record["over_16ms"] != sum(t > 16667 for t in us)):
                raise ValueError(f"Frame totals disagree in {path} run {i+1}")
        samples = [r["scroll_us"] for r in frames]
        summary["wheel"] = distribution(samples)
        summary["wheel_n"] = len(samples)
        summary["over_16ms"] = sum(t > 16667 for t in samples)
    return summary


def collect(folder):
    result = {}
    for path in sorted(folder.glob("media-grid-*.csv")):
        if path.name.endswith((".samples.csv", ".frames.csv")):
            continue
        result[path.stem.removeprefix("media-grid-")] = summarize(path)
    if not result:
        raise ValueError(f"No media-grid-*.csv in {folder}")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    report = collect(args.folder)
    if args.json:
        args.json.write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")
    print(f"{'case':<20} {'runs':>5} {'tiles':>6} {'first ms':>10} {'full ms':>10} {'p95 ms':>10} {'peak MiB':>10} {'files/s':>10}")
    for name, row in report.items():
        speed = f"{row['rate'][0]:.1f}" if "rate" in row else ""
        print(f"{name:<20} {row['n']:5d} {row['shown'][0]:6.0f} {row['first_picture'][0]:10.2f} "
              f"{row['viewport'][0]:10.2f} {row['viewport'][1]:10.2f} {row['peak_rss'][0]:10.1f} {speed:>10}")
