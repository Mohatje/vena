"""Verify the bundled performance report using only its raw trials and metadata."""
import csv
import json
from pathlib import Path
from statistics import median
import tempfile
import zipfile

from compare import HERE, PLAN
from report import REPEATED, generate
from session_data import NAMES
from keyboard import NAME as KEYBOARD


def verify(filename):
    expected = {"report.html","metadata.json","README.md","summary.csv"}
    raw = {"raw/"+group+".csv" for group, *_ in PLAN}
    with zipfile.ZipFile(filename) as bundle, tempfile.TemporaryDirectory() as tmp:
        if NAMES.intersection(bundle.namelist()):
            raw.update(NAMES)
        if KEYBOARD in bundle.namelist():
            raw.add(KEYBOARD)
        if "windows-icons.csv" in bundle.namelist():
            raw.add("windows-icons.csv")
        if any(name.startswith("repeat/") for name in bundle.namelist()):
            raw.update(f"repeat/{name}.csv" for name in REPEATED)
            expected.add("repeat/summary.csv")
        if sorted(bundle.namelist()) != sorted(expected | raw):
            raise ValueError(f"Unexpected report contents in {filename.name}")
        if sum(item.file_size for item in bundle.infolist()) > 64*1024*1024:
            raise ValueError("Unexpected report size")
        root = Path(tmp)
        for name in raw | {"metadata.json"}:
            (root/name).parent.mkdir(exist_ok=True)
            (root/name).write_bytes(bundle.read(name))
        generate(root,root/"rebuilt.zip")
        with zipfile.ZipFile(root/"rebuilt.zip") as rebuilt:
            for name in expected:
                if rebuilt.read(name) != bundle.read(name):
                    raise ValueError(f"{name} differs from regenerated report")
    print("Verified raw benchmark records, statistics and offline HTML")


# Table order, underlying metric and displayed precision in docs/validation.md.
WINDOWS_METRICS = (
    # Folder navigation
    ("open100", "first_us", 1),
    ("open100", "full_us", 1),
    ("scan100", "filter_us", 2),
    ("start100", "full_us", 0),
    ("scroll100", "scroll_us", 0),
    ("repeat_scroll100", "scroll_us", 0),
    ("idle100", "rss_bytes", 0),
    ("idle100", "cpu_one_core_pct", 2),
    # Details scroll diagnostics
    ("scroll_stages", "input_us", 2),
    ("scroll_stages", "art_us", 2),
    ("scroll_stages", "layout_us", 2),
    ("scroll_stages", "present_us", 1),
    ("scroll_stages", "fence_us", 1),
    ("scroll_stages", "scroll_us", 0),
    ("scroll_warp", "scroll_us", 0),
    # Sorting
    ("listing", "directory_ns", 2),
    ("listing", "already_sorted_ns", 2),
    ("listing", "numbered_ns", 2),
    ("listing", "common_prefix_ns", 2),
    ("listing", "nested_ns", 2),
    ("listing", "unicode_ns", 2),
    ("listing", "mixed_ns", 2),
    # Power selection and switching
    ("power", "folder_list_ns", 3),
    ("power", "folder_fuzzy_ns", 3),
    ("power", "lazy_workspace_ns", 3),
    ("power", "mark_matches_ns", 2),
    ("power", "invert_ns", 2),
    ("power", "same_extension_ns", 2),
    ("power", "save_all_ns", 2),
    ("power", "restore_all_ns", 2),
    # Media browsing
    ("mixed", "first_picture_us", 1),
    ("mixed", "viewport_us", 1),
    ("launch", "viewport_us", 0),
    ("mixed", "uploads", 0),
    ("mixed", "peak_rss", 0),
    ("mixed", "over_16ms", 0),
    ("repeat_mixed", "uploads", 0),
    ("repeat_mixed", "over_16ms", 0),
    ("walk_mixed", "elapsed_us", 2),
    ("walk_mixed", "cells_per_sec", 0),
    ("walk_mixed", "uploads", 0),
    ("walk_mixed", "peak_rss", 0),
    # Dense 4K scroll
    ("grid4k", "viewport_us", 0),
    ("grid4k", "uploads", 0),
    ("grid4k", "peak_rss", 0),
    ("grid4k", "over_16ms", 0),
    ("grid4k", "scroll_p95_us", 1),
    ("repeat_grid4k", "uploads", 0),
    ("repeat_grid4k", "over_16ms", 0),
    ("submit4k", "uploads", 0),
    ("submit4k", "peak_rss", 0),
    ("submit4k", "over_16ms", 0),
    ("submit4k", "scroll_p95_us", 1),
    # File operations
    ("operations", "new_file_ns", 2),
    ("operations", "new_folder_ns", 2),
    ("operations", "rename_ns", 2),
    ("operations", "undo_rename_ns", 2),
    ("operations", "preview_text_100_ns", 2),
    ("operations", "preview_folder_25_ns", 2),
    ("operations", "identity_1000_ns", 2),
    ("operations", "copy_files_96_ns", 2),
    ("operations", "copy_tree_ns", 2),
    ("operations", "copy_32mib_ns", 2),
    ("operations", "collisions_1000_ns", 2),
    ("operations", "move_files_96_ns", 2),
    ("operations", "undo_move_96_ns", 2),
)


def display(key, number, digits):
    if key == "elapsed_us":
        return f"{number/1_000_000:.{digits}f} s"
    if key.endswith("_us"):
        return f"{number/1_000:.{digits}f} ms"
    if key.endswith("_ns"):
        return f"{number/1_000_000:.{digits}f} ms"
    if key == "cpu_one_core_pct":
        return f"{number:.{digits}f}%"
    if key in {"peak_rss", "rss_bytes"}:
        return f"{number / (1024*1024):.{digits}f} MiB"
    return f"{number:.{digits}f}"


def measurement_rows(results):
    for case, key, digits in WINDOWS_METRICS:
        values = []
        for label in ("before", "current"):
            if case == "power" and label == "before":
                values.append("—")
                continue
            samples = [v[key] for t,v in results[case,label].items() if t > 0]
            values.append(display(key, median(samples), digits))
        yield f"| {values[0]} | {values[1]} | {len(samples)} |"


def verify_windows_trials(version, check_guide=True):
    """Check trial coverage, executable identity and published medians."""
    source = HERE/"results"/f"{version}-windows.csv"
    results = {}
    binaries = {}
    with source.open(newline="", encoding="utf-8") as file:
        for record in csv.DictReader(file):
            case, label = record["case"], record["label"]
            group = results.setdefault((case, label), {})
            trial = int(record["trial"])
            assert trial not in group
            probe = case if case in {"listing","operations","power","submit4k","scroll_stages"} else "app"
            digest = record["sha256"]
            assert len(digest) == 64 and binaries.setdefault((probe,label), digest) == digest
            values = json.loads(record["values"])
            group[trial] = values
            case = case.removeprefix("repeat_")
            if case in {"mixed", "grid4k", "submit4k", "launch", "walk_mixed"}:
                count = 675 if case in {"grid4k", "submit4k"} else 48
                assert values["visible"] == values["shown"] == count and values["entries"] == 50000
                assert values["failed"] == values["fallback"] == values.get("missing_cells", 0) == 0
                if case == "walk_mixed":
                    assert values["covered"] == 50000 and values["pages"] == 1042
                    if version == "0.5.0":
                        assert values["videos"] == 500 and values["decoded"] == 50000
                        rate = 50_000_000_000 / values["elapsed_us"]
                        assert abs(rate - values["cells_per_sec"]) < 0.001
                    continue
                frames = json.loads(record["frames"])
                assert values["end_shown"] == count and values["end_failed"] == 0
                assert values["extra_decodes"] == values["extra_uploads"] == 0
                assert values["frames"] == len(frames) == 120
                assert values["scroll_p95_us"] == sorted(frames)[113]
                assert values["over_16ms"] == sum(t > 16667 for t in frames)
            if case.startswith("scroll"):
                assert values["frames"] == 120 and values["top"] == 360
    cases = {"scan100", "open100", "start100", "scroll100", "mixed", "grid4k", "launch"}
    if version == "0.5.0":
        cases.update({"listing", "submit4k", "scroll_stages", "scroll_warp",
                      "repeat_scroll100", "repeat_mixed", "repeat_grid4k"})
        assert set(results["power", "current"]) == set(range(10))
        for label in ("before", "current"):
            idle = results["idle100", label]
            assert set(idle) == set(range(6))
            for values in idle.values():
                assert values["idle_us"] >= 6_000_000 and values["entries"] == 100000
    for label in ("before", "current"):
        for case in cases:
            assert set(results[case, label]) == set(range(10)), (case, label)
        assert set(results["walk_mixed", label]) == {1, 2, 3}
        assert set(results["operations", label]) == set(range(8))
    # Keep old raw trials testable after the current guide moves on.
    if check_guide and version == "0.5.0" and (HERE.parent/"VERSION").read_text().strip() == version:
        guide = (HERE.parent/"docs/validation.md").read_text(encoding="utf-8")
        rows = [line for line in guide.splitlines() if line.startswith("| ") and line.endswith((" 9 |"," 7 |"," 5 |"," 3 |"))]
        for row, expected in zip(rows, measurement_rows(results), strict=True):
            assert row.endswith(expected), (row, expected)
    print(f"Verified Windows {version} navigation, file engine and media measurements")
    return results


def verify_gallery_trials():
    """Recompute the Windows table for 0.6.0 from the three measured builds."""
    labels = ("r05", "c21", "c22")
    samples, binaries = {}, {}
    with (HERE/"results/0.6.0-windows.csv").open(newline="", encoding="utf-8") as file:
        for record in csv.DictReader(file):
            case, label = record["case"], record["label"]
            digest = record["sha256"]
            assert label in labels and len(digest) == 64
            assert binaries.setdefault(label, digest) == digest
            trial = int(record["trial"])
            runs = samples.setdefault((case, label), {})
            assert trial not in runs
            v = runs[trial] = json.loads(record["values"])
            grid = case.removeprefix("walk_")
            visible = 675 if grid == "grid4k" else 48
            count = 64 if grid == "screens" else 50000
            assert v["entries"] == count and v["visible"] == v["shown"] == visible
            assert v["failed"] == v["fallback"] == v.get("disk_hits", 0) == v.get("disk_writes", 0) == 0
            if case.startswith("walk_"):
                assert v["covered"] == v["decoded"] == count
                assert v["pages"] == (count + visible - 1) // visible
                assert v["videos"] == (0 if grid == "screens" else 500)
                assert v["missing_cells"] == v["discarded"] == 0
            else:
                frames = json.loads(record["frames"])
                assert v["end_failed"] == 0 and v["frames"] == len(frames) == 120
                assert v["scroll_p95_us"] == sorted(frames)[113]
    assert len(set(binaries.values())) == len(labels)
    cases = {"mixed", "grid4k", "screens", "walk_mixed", "walk_grid4k", "walk_screens"}
    assert set(samples) == {(case, label) for case in cases for label in labels}
    assert all(set(runs) == set(range(7)) for runs in samples.values())

    metrics = [(case, key, digits) for case in ("walk_mixed", "walk_grid4k")
               for key, digits in (("first_picture_us", 2), ("viewport_us", 2), ("elapsed_us", 3))]
    metrics.extend((case, "scroll_p95_us", 2) for case in ("mixed", "grid4k"))
    guide = (HERE.parent/"docs/preview.md").read_text(encoding="utf-8")
    table = guide.split("## What the timer measured", 1)[1].split("\n## ", 1)[0]
    rows = [line for line in table.splitlines() if line.startswith("| ")][2:]
    for row, (case, key, digits) in zip(rows, metrics, strict=True):
        expected = [display(key, median(samples[case, label][i][key] for i in range(1, 7)), digits)
                    for label in labels]
        assert row.endswith("| " + " | ".join(expected) + " |"), (row, expected)
    print("Verified Windows 0.6.0 gallery coverage, frame times and published medians")


if __name__=="__main__":
    verify_windows_trials("0.4.0")
    verify_windows_trials("0.5.0")
    verify_gallery_trials()
    version = (HERE.parent/"VERSION").read_text(encoding="ascii").strip()
    report = HERE.parent/"benchmarks"/(version+".zip")
    if not report.is_file():
        # The README links to this paired report until a new comparison is published.
        report = HERE.parent/"benchmarks"/"0.2.0.zip"
    if report.is_file():
        verify(report)
    else:
        print("No paired performance report for this version")
