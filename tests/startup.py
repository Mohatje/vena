"""Stress the experimental DComp device handover on a supported Windows PC.

Build with python tests/build_probe.py startup out/startup.exe and pass the
result here. Requires hardware D3D12, AC power, at least twelve processors
available to the app, 100% Windows scaling, and no WARP/debug overrides.
The probe deliberately fails if Windows never selects the hardware device.
"""
import argparse
from pathlib import Path
import re
from statistics import median
import subprocess
import tempfile

from PIL import Image, ImageChops


def trial(app, work, mode):
    args = [app, *["spin", "close"][:mode]]
    result = subprocess.run(args, cwd=work, creationflags=subprocess.CREATE_NO_WINDOW,
                            capture_output=True, timeout=15)
    data = (result.stdout + result.stderr).decode("utf-8", "replace")
    assert result.returncode == 0, (args, result.returncode, data)
    event = re.search(r"GPU handover (\d+) (\d+)", data)
    assert event and int(event[1]) == (mode != 2), data
    if mode == 0:
        with Image.open(work / "first.png") as original, Image.open(work / "new.png") as final:
            assert original.size == final.size
            difference = ImageChops.difference(original.convert("RGB"), final.convert("RGB"))
            # Hardware and WARP antialiasing can round differently.
            assert max(high for low, high in difference.getextrema()) <= 3, difference.getbbox()
    return int(event[2])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("--rounds", default=8, type=int)
    args = parser.parse_args()
    times = []
    for _ in range(args.rounds):
        for mode in range(3):
            with tempfile.TemporaryDirectory(prefix="harepath-launch-") as work:
                switch = trial(args.app.resolve(strict=True), Path(work), mode)
            if mode != 2:
                times.append(switch)
    print(f"{3*args.rounds} launches passed, {len(times)} handovers, "
          f"median {median(times)/1000:.2f} ms, max {max(times)/1000:.2f} ms")
