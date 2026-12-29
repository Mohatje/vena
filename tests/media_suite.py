"""Run Harepath's repeatable, sequential thumbnail workloads on generated media."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys

from summarize_media import collect

BASE = Path(__file__).resolve().parents[1] / ".local/fixtures"

# Keep the first screen identical for the folder size sweep. The real-photo
# sample is optional. No command downloads images or reads the home library.
CASES = (
    ("mixed", "media-50000", 30, "--trace"),
    ("start", "media-50000", 20, "--trace --start"),
    ("100", "subsets/100", 20, ""),
    ("1000", "subsets/1000", 20, ""),
    ("10000", "subsets/10000", 20, ""),
    ("photos", "photos", 20, "--trace"),
    ("camera", "camera-128", 20, "--trace"),
    ("clips", "subsets/videos", 20, "--trace"),
    ("screens", "screens-64", 20, "--trace"),
    ("uhd", "uhd-64", 20, "--trace"),
    ("window-4k", "media-50000", 15, "--trace --uhd"),
    ("software", "media-50000", 5, "--trace --software"),
    ("walk", "media-50000", 3, "--walk --trace"),
    ("walk-clips", "subsets/videos", 3, "--walk --trace"),
    ("walk-photos", "photos", 1, "--walk --trace"),
    ("walk-camera", "camera-128", 1, "--walk --trace"),
    ("walk-uhd", "uhd-64", 1, "--walk --trace"),
    ("walk-screens", "screens-64", 1, "--walk --trace"),
    ("footage", "clips-20000", 20, "--trace"),
    ("walk-footage", "clips-20000", 3, "--walk --trace"),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path)
    parser.add_argument("output", type=Path, help="a new folder for this benchmark")
    parser.add_argument("--photos", type=Path, help="optional real-photo folder")
    parser.add_argument("--only", nargs="+", choices=[c[0] for c in CASES])
    parser.add_argument("--once", action="store_true", help="one trial per case for checking setup")
    args = parser.parse_args()
    exe = args.exe.resolve()
    if not exe.is_file():
        parser.error(f"No executable at {exe}")
    cases = []
    for name, folder, count, flags in CASES:
        if args.only and name not in args.only:
            continue
        if folder == "photos":
            if args.photos is None:
                if args.only:
                    parser.error(f"--photos is required for {name}")
                continue
            path = args.photos.resolve()
        else:
            path = BASE/folder/"Library"
        if not path.is_dir():
            parser.error(f"Generate the input directory first. Missing {path}")
        cases.append((name, path, 1 if args.once else count, flags))
    args.output.mkdir(exist_ok=False, parents=True)
    checksum = sha256(exe.read_bytes()).hexdigest()
    script = Path(__file__).with_name("measure_media.py")
    for name, path, count, flags in cases:
        target = args.output/f"media-grid-{name}.csv"
        print(f"{name}  {count} run(s)", flush=True)
        subprocess.run([sys.executable, script, exe, path, "--strict", "--csv", target,
                        "--runs", str(count), *flags.split()], check=True)
    if sha256(exe.read_bytes()).hexdigest() != checksum:
        raise RuntimeError("The executable changed during the benchmark.")
    summary = json.dumps(collect(args.output), indent=2)
    (args.output/"media-summary.json").write_text(summary+"\n", encoding="utf-8")
    print(f"Recorded {len(cases)} cases for SHA-256 {checksum}")


if __name__ == "__main__":
    main()
