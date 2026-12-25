"""Check compact Windows row counts and spacing in actual rendered PNGs."""
import argparse
from pathlib import Path
from statistics import median
import tempfile

from PIL import Image

from smoke import ROOT, run, verify_png


def check_rows(frame, scale, gutter, count):
    # A horizontal scan through the row numbers picks up glyphs. A selected
    # row still has a uniform background here, so selection cannot add rows.
    pixels = frame.load()
    start = (gutter-13)*scale
    stop = (gutter+14)*scale
    bands = []
    previous = False
    for y in range(84*scale, frame.height-22*scale):
        scan = [pixels[x, y][:3] for x in range(start, stop)]
        glyph = any(max(channel)-min(channel) > 42 for channel in zip(*scan))
        if glyph and not previous:
            bands.append(y/scale)
        previous = glyph
    assert len(bands) == count, (gutter, count, bands)
    gaps = [b-a for a, b in zip(bands, bands[1:])]
    assert min(gaps) >= 18 and max(gaps) <= 22 and 19.5 <= median(gaps) <= 20.5, gaps


def density(exe, scale):
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/"out", prefix="density-") as tmp:
        parent = Path(tmp)/"Projects"
        folder = parent/"Alpha"
        folder.mkdir(parents=True)
        for i in range(64):
            (folder/f"report {i}.txt").write_text(f"Test {i}\n", encoding="utf-8")
            (parent/f"Project {i}").mkdir()
        for theme, scene, width, height, count, gutters, mode in [
            ("dark", "list", 1200, 750, 32, [180], "--hardware"),
            ("light", "list", 1200, 750, 32, [180], "--software"),
            ("dark", "split", 1200, 750, 32, [180, 702], "--hardware"),
            ("light", "list", 1440, 900, 39, [180], "--hardware"),
            ("dark", "list", 590, 360, 12, [23], "--hardware"),
        ]:
            png = Path(tmp)/f"{scene}-{width}-{theme}.png"
            run(exe, "--headless-daemon", "--shot", png, "--"+theme,
                "--scene", scene, "--width", str(width), "--height", str(height), mode, folder)
            verify_png(png, width*scale, height*scale)
            with Image.open(png) as frame:
                for gutter in gutters:
                    check_rows(frame, scale, gutter, count)
            print(f"{scale}x {width} x {height} {theme} {scene} passed, {count} rows per pane")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("executable", type=Path)
    parser.add_argument("--scale", type=int, choices=[1, 2], default=1,
                        help="Expected backing scale of the supplied headless build")
    args = parser.parse_args()
    density(args.executable.resolve(), args.scale)
