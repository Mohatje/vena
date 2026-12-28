"""Exercise editor input, folder switching and selection in real rendered frames.
All demo files, app state and input are local to the probe. No user settings.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from PIL import Image

import build_probe
from media_render import cells, close, color

ROOT = build_probe.ROOT


def replay(exe, base, mode, frames, dest, size=(992, 610)):
    process = subprocess.run([exe, "--headless-daemon", "--no-settings", "--shot", mode, "--scene", mode,
                    "--dark", "--width", str(size[0]), "--height", str(size[1]), *([dest] if dest else [])],
                   cwd=base, timeout=120, stderr=subprocess.PIPE, text=True, encoding="utf-8", errors="replace")
    if process.returncode:
        raise RuntimeError(f"{mode} exited with {process.returncode}\n{process.stderr[-2400:]}")
    found = list(base.glob(mode+"-*.png"))
    assert len(found)==frames, (mode, len(found), frames)
    for path in found:
        with Image.open(path) as im:
            # The path scenes vary zoom. Rounding the logical size to pixels
            # can add one pixel at 125% (e.g. 794 * 1.25 = 992.5).
            tolerance = 1 if mode in ("drag", "path") else 0
            assert max(abs(a-b) for a,b in zip(im.size, size))<=tolerance, (path, im.size)
    if mode == "path":
        bounds = re.findall(r"highlight (\d+) (\d+) (\d+) (\d+) (\d+)", process.stderr)
        assert [int(r[4]) for r in bounds] == [80, 100, 125, 160], process.stderr
        for record in bounds:
            check_highlight(base, *map(int, record))
    print("verified", mode, frames, "frames", flush=True)


def check_highlight(base, frame, start, end, center, zoom):
    r"""C:\Games must select Games from its first pixel, with a vertical inset."""
    with Image.open(base/f"path-{frame}.png") as shot:
        im = shot.convert("RGB")
    pixels = []
    for y in range(center-24, center+25):
        for x in range(start-14, end+15):
            r,g,b = im.getpixel((x,y))
            if b-r > 55 and b-g > 45 and b > 125:
                pixels.append((x,y))
    assert pixels, (zoom, "selection was missing on the first frame")
    xs,ys = zip(*pixels)
    # Allow for the one-pixel caret drawn over the left selection edge,
    # and logical-to-device rounding on the fractional zoom levels.
    assert abs(min(xs)-start) <= 3 and abs(max(xs)+1-end) <= 2, (zoom, start, end, min(xs), max(xs))
    assert 16 <= (max(ys)-min(ys)+1)*100/zoom <= 21, (zoom, min(ys), max(ys))


def workspace(exe, base, project):
    """Fresh processes with a disposable settings folder and a missing drive."""
    (base/".harepath-input").touch()
    path = base/"settings/Harepath/workspace.json"
    size = (1340, 710)
    replay(exe, base, "session-save", 8, project/"Frames", size)
    state = json.loads(path.read_text(encoding="utf-8"))
    a,b = state["tabs"]
    assert a["side"] == 2 and a["zoomed"] and state["active"] == 0
    assert [Path(f).name for f in a["folders"]] == ["Frames", "Notes", "Exports"]
    assert [c["millionths"] for c in a["cuts"]] == [403000, 612000]
    assert [c["down"] for c in a["cuts"]] == [False, True]
    assert [Path(f).name for f in b["folders"]] == ["Archive"]
    replay(exe, base, "session-explicit", 2, project/"Selects", size)
    assert json.loads(path.read_text(encoding="utf-8")) == state
    replay(exe, base, "session-load", 4, None, size)
    state = json.loads(path.read_text(encoding="utf-8"))
    drive = project/"Unplugged"
    state["tabs"][0]["folders"][2] = str(drive)
    path.write_text(json.dumps(state), encoding="utf-8")
    replay(exe, base, "session-missing", 2, None, size)
    assert Path(json.loads(path.read_text(encoding="utf-8"))["tabs"][0]["folders"][2]) == drive
    drive.mkdir()
    replay(exe, base, "session-clear", 3, None, size)
    assert json.loads(path.read_text(encoding="utf-8"))["tabs"] == []


def wheel(exe, base):
    """Check cell identity across reuse, reversal, sorting and a layout change."""
    folder = base/"wheel"
    folder.mkdir()
    # Full final rows in 4, 6, 11 and 16 columns. Reversing the sort leaves
    # the originally focused first item on the final row of the last page.
    count = 1056
    for i in range(count):
        Image.new("RGB", (192,112), color(i)).save(folder/f"Tile {i:04}.png")
    steps = [1]*7+[-1]*4+[12,-9]
    for width,height,cols,visible in [(590,360,4,12), (1200,750,6,48),
                                      (1920,1080,11,132), (2560,1440,16,256)]:
        run = base/f"scroll-{width}"
        run.mkdir()
        replay(exe, run, "wheel", 18, folder, (width,height))
        top = verified = 0
        for frame in range(18):
            if frame == 16:  # switch through Details before returning to the same grid
                continue
            with Image.open(run/f"wheel-{frame}.png") as shot:
                im = shot.convert("RGB")
            for xy,i in cells(im,count,"grid"):
                expected = top*cols+i if frame <= len(steps) else visible-1-i
                pixel = im.getpixel(xy)
                assert close(pixel,color(expected)), (width, frame, i, xy, pixel, expected, color(expected))
                verified += 1
            if frame < len(steps):
                top += steps[frame]
        assert verified == 17*visible
        print("verified", verified, "cell positions during wheel, reversal, jump, sort and reload")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe",type=Path)
    parser.add_argument("--frames", type=Path, help="Keep four representative frames for visual review")
    parser.add_argument("--skip-wheel",action="store_true")
    args=parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="harepath-input-") as tmp:
        # Keep the CI screenshots on descriptive ancestors only, even when
        # Harepath has room for a long breadcrumb trail. Resolve macOS /var links.
        base = Path(tmp).resolve()/"Earth observations/Photo library/Editorial projects/Mission 74/October 2025/Studio/Workspace"
        base.mkdir(parents=True)
        if args.probe:
            exe=args.probe.resolve()
        else:
            exe=base/"test.exe"
            build_probe.build(ROOT,"showcase",exe)
        try:
            src=base/"src"
            src.mkdir()
            (src/"example.txt").write_text("Harepath", encoding="utf-8")
            replay(exe, base, "drag", 13, src)
            replay(exe, base, "path", 13, src)
            replay(exe, base, "long", 6, src)
            replay(exe, base, "recover", 7, src)
            project=base/"Orbit"
            for name in ("Frames","Notes","Archive/Frames","Selects","Exports"):
                (project/name).mkdir(parents=True)
            for i in range(20):
                name="light" if i%5==0 else "dark"
                Image.new("RGB", (64,48), color(i)).save(project/"Frames"/f"{name}-{i}.jpg")
            replay(exe, base, "folders", 8, project/"Frames")
            replay(exe, base, "selection", 11, project/"Frames")
            workspace(exe, base, project)
            if not args.skip_wheel:
                wheel(exe, base)
        finally:
            if args.frames:
                args.frames.mkdir(parents=True, exist_ok=True)
                for name, label in [("path-7","path-selection"), ("folders-2","folder-switcher"),
                                    ("selection-10","selection-tools"), ("session-load-1","restored")]:
                    image = base/f"{name}.png"
                    if image.is_file():
                        shutil.copyfile(image, args.frames/f"{label}.png")


if __name__=="__main__":
    main()
