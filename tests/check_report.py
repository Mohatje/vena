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


def verify_windows_trials():
    """Recompute the table in docs/validation.md, excluding the warm-up rows."""
    source = HERE/"results/0.4.0-windows.csv"
    results = {}
    with source.open(newline="", encoding="utf-8") as file:
        for record in csv.DictReader(file):
            case = record["case"]
            group = results.setdefault((case, record["label"]), {})
            trial = int(record["trial"])
            assert trial not in group
            values = json.loads(record["values"])
            group[trial] = values
            if case in {"mixed", "grid4k", "launch", "walk_mixed"}:
                assert values["visible"] == (675 if case == "grid4k" else 48)
                assert values["failed"] == values["fallback"] == values.get("missing_cells", 0) == 0
            if case == "walk_mixed":
                assert values["covered"] == 50000 and values["pages"] == 1042
    for label in ("before", "current"):
        for case in ("scan100", "open100", "start100", "scroll100", "mixed", "grid4k", "launch"):
            assert set(results[case, label]) == set(range(10))
        assert set(results["walk_mixed", label]) == {1, 2, 3}
        assert set(results["operations", label]) == set(range(8))
    # Keep the archived trials usable when the main validation guide moves on.
    if (HERE.parent/"VERSION").read_text(encoding="ascii").strip() == "0.4.0":
        guide = (HERE.parent/"docs/validation.md").read_text(encoding="utf-8")
        for case, key, digits in (
            ("open100","first_us",1), ("open100","full_us",1), ("scan100","filter_us",2),
            ("start100","full_us",0), ("mixed","first_picture_us",1), ("mixed","viewport_us",1),
            ("launch","viewport_us",0), ("grid4k","viewport_us",0), ("walk_mixed","elapsed_us",2)
        ):
            samples = [v[key] for t,v in results[case,"current"].items() if t > 0]
            factor, unit = (1000000, "s") if case == "walk_mixed" else (1000, "ms")
            value = f"{median(samples)/factor:.{digits}f} {unit}"
            assert f"| {value} | {len(samples)} |" in guide, (case, key, value)
    print("Verified Windows navigation, file engine and media measurements")


if __name__=="__main__":
    verify_windows_trials()
    version = (HERE.parent/"VERSION").read_text(encoding="ascii").strip()
    report = HERE.parent/"benchmarks"/(version+".zip")
    if not report.is_file():
        # The README links to this paired report until a new comparison is published.
        report = HERE.parent/"benchmarks"/"0.2.0.zip"
    if report.is_file():
        verify(report)
    else:
        print("No paired performance report for this version")
