"""Verify Harepath's composited NSWindow, including the native titlebar, on macOS."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from PIL import Image, ImageChops, ImageDraw

from build_probe import ROOT, build


def verify(base):
    meta = json.loads(base.with_suffix(".json").read_text())
    with Image.open(base.with_suffix(".png")) as capture:
        image = capture.convert("RGB")
    width, height = image.size
    scale = width / meta["width"]
    assert abs(height / meta["height"] - scale) < .02, (base, image.size, meta)
    left, bottom = meta["reserved"]
    assert len(meta["buttons"]) == 3 and left > 40 and bottom >= 16, meta
    # Mask only the actual NSButton frames. A Harepath logo or tab underneath
    # them leaves bright ink in the gaps or immediately below the buttons.
    bar = image.crop((0, 0, round(left * scale), round(bottom * scale)))
    draw = ImageDraw.Draw(bar)
    background = bar.getpixel((round((left - 3) * scale), round(10 * scale)))
    for x, y, x1, y1 in meta["buttons"]:
        assert 0 < x < x1 <= left - 5 and 0 <= y < y1 <= bottom - 2, meta
        button = bar.crop(tuple(round(a * scale) for a in (x, y, x1, y1)))
        assert max(hi - lo for lo, hi in button.getextrema()) > 35, ("Missing button", base, meta)
        draw.rectangle((x * scale - 2, y * scale - 2, x1 * scale + 2, y1 * scale + 2), fill=background)
    diff = ImageChops.difference(bar, Image.new("RGB", bar.size, background))
    # Ignore rounded window corners. Check light and dark themes equally.
    ink = sum(diff.crop((round(5 * scale), 0, *bar.size)).convert("L").histogram()[64:])
    assert ink < 4 * scale * scale, ("Content beneath native window buttons", base, ink, meta)
    # A blank Metal surface can still have a perfectly good title bar.
    body = image.crop((0, round(48 * scale), width, height - round(30 * scale)))
    tones = body.convert("L").histogram()
    assert min(sum(tones[:110]), sum(tones[110:])) > 500 * scale, ("Empty content", base)
    print(f"{base.name}: {width}x{height}, {meta['zoom']:.0%}, reserved {left}x{bottom} pt")
    return image


def main():
    out = ROOT / "out/mac-window"
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / "out") as tmp:
        folder = Path(tmp)
        app = folder / "Harepath.app"
        if (ROOT / "dist/Harepath.app").is_dir():
            shutil.copytree(ROOT / "dist/Harepath.app", app)
        else:
            (app / "Contents/MacOS").mkdir(parents=True)
            shutil.copyfile(ROOT / "scripts/Info.plist", app / "Contents/Info.plist")
        exe = app / "Contents/MacOS/Harepath"
        build(ROOT, "mac-window", exe)
        subprocess.run(["codesign", "--force", "--sign", "-", app], check=True)
        project = folder / "Workspace/Studio/Development/Projects/Archive/Photos"
        project.mkdir(parents=True)
        for name in ("Exports", "Originals", "Recent"):
            (project / name).mkdir()
        (project / "Originals/Move test.txt").write_text("test data", encoding="utf-8")
        for i in range(45):
            (project / f"Frame {i:02}.txt").write_text("Harepath\n", encoding="utf-8")
        frames = folder / "frames"
        frames.mkdir()
        try:
            subprocess.run([exe, "--no-settings", "--dark", "--width", "960", "--height", "590", project],
                           env={**os.environ, "HAREPATH_MAC_FRAMES": str(frames), "HAREPATH_MAC_PROJECT": str(project)},
                           timeout=40, check=True)
            assert (project / "Originals/Move test.txt").read_text() == "test data"
            assert (project / "Move test.txt").read_text() == "test data"
        finally:
            for path in frames.glob("*.png"):
                shutil.copyfile(path, out / path.name)
        images = {name: verify(frames / name)
                  for name in ("normal", "collapsed", "small", "narrow", "large", "settings", "folder", "path")}
        assert images["narrow"].width < images["normal"].width
        for a, b in (("normal", "collapsed"), ("large", "settings")):
            delta = ImageChops.difference(images[a], images[b]).convert("L")
            assert sum(delta.histogram()[45:]) > 2500, (a, b, "Window did not change")


if __name__ == "__main__":
    main()
