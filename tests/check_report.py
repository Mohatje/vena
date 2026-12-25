"""Verify the bundled performance report using only its raw trials and metadata."""
from pathlib import Path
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


if __name__=="__main__":
    version = (HERE.parent/"VERSION").read_text(encoding="ascii").strip()
    report = HERE.parent/"benchmarks"/(version+".zip")
    if not report.is_file():
        # The README links to this paired report until a new comparison is published.
        report = HERE.parent/"benchmarks"/"0.2.0.zip"
    if report.is_file():
        verify(report)
    else:
        print("No paired performance report for this version")
