"""Check the PowerShell benchmark on small, disposable folders."""
import csv
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def verify(exe, script):
    out = ROOT / "out"
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out, prefix="measure-") as work:
        area = Path(work)
        album = area / "Photo [3] & 新"
        album.mkdir()
        cache = area / "private"
        dest = area / "timings.csv"
        digest = sha256(exe.read_bytes()).hexdigest().upper()

        def run(*extra, expected=True):
            result = subprocess.run(
                ["powershell.exe", "-NoProfile", "-File", script, "-Folder", album, "-App", exe, *extra],
                env={**os.environ, "HAREPATH_BENCH_CACHE": str(cache)}, timeout=120,
                cwd=area, capture_output=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            assert (result.returncode == 0) == expected, (result.stdout, result.stderr)
            assert not cache.exists()
            return result.stdout

        for i in range(72):
            pixel = bytes((12 + i, 121, 215))
            (album / f"picture {i:03}.ppm").write_bytes(b"P6\n128 96\n255\n" + pixel * (128*96))
        output = run("-FourK", "-Runs", "2", "-Csv", dest)
        assert b"Median over 2" in output and b"folder visit time only" not in output
        raw = dest.read_bytes()
        assert b"Photo" not in raw and str(area).encode("utf-8") not in raw
        visits = list(csv.DictReader(raw.decode("utf-8-sig").splitlines()))
        assert [x["visit"] for x in visits] == ["0","1","2"]
        for row in visits:
            assert row["entries"] == row["drawn_cells"] == row["decode_attempts"] == "72"
            assert row["disk_hits"] == row["disk_writes"] == row["missing_cells"] == "0"
            assert row["width"] == "3840" and row["height"] == "2160"
            assert row["sha256"] == digest and int(row["elapsed_us"]) > 0
        run("-Csv", dest, expected=False)
        assert raw == dest.read_bytes()
        (album / "Notes.txt").write_text("notes", encoding="utf-8")
        (album / "Other").mkdir()
        (album / "bad.jpg").write_bytes(b"bad")
        assert b"folder visit time only" in run("-Runs", "1", "-FourK")
        assert len(list(album.iterdir())) == 75
        print("Verified warm-up, 4K readback, mixed media warning, hash, new CSV and isolated settings.")


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve(), ROOT/"scripts/Measure-Harepath.ps1")
