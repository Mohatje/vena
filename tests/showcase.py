"""Create the README screenshots from real, settled states of a test build.

Run 'python tests/showcase.py' on Windows after installing the build tools.
This downloads the credited photo fixtures and writes PNGs to out/showcase.
No interactive window is opened. Use --probe to reuse a compiled test build.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import build_probe
import space_photos

ROOT = Path(__file__).resolve().parents[1]
# Display names are examples. Numbers refer to tests/space_photos.json.
PHOTOS = {
    "Airglow": 1, "Alpine lakes": 52, "Archipelago": 51, "Aurora": 33,
    "Bay": 10, "Blue hour": 4, "City lights": 7, "Cloud deck": 53,
    "Coastline": 54, "Dunes": 46, "Evening haze": 28, "Foothills": 49,
    "Highlands": 38, "Island lights": 25, "Lake": 55, "Low light": 31,
    "Night sky": 36, "River": 16, "Shoreline": 22, "Twilight": 41,
}
SCENES = {
    "panes":   (1440, 662, "dark", 18),
    "copy":    (1160, 548, "dark", 30),
    "gallery": (1240, 662, "dark", 4),
    "tabs":    (780,  484, "light", 4),
    "folders": (876,  494, "dark", 8),
    "selection": (1240, 558, "dark", 11),
    "search":  (1100, 512, "light", 6),
}


def sample_project(studio, images):
    (studio/".vena-demo").touch()
    root = studio/"Orbit"
    for folder in ("Frames", "Selects", "Notes", "Exports", "Archive/Frames"):
        (root/folder).mkdir(parents=True)
    for i, (name, number) in enumerate(PHOTOS.items()):
        targets = ["Frames"]
        if i in (0, 2, 6, 9, 10, 12, 14, 17):
            targets.append("Selects")
        for group in targets:
            path = root/group/(name+".jpg")
            shutil.copyfile(images[number], path)
            timestamp = 1760173200 + 6311*i + (86400 if group=="Selects" else 0)
            os.utime(path, (timestamp, timestamp))
    for i, region in enumerate(("Coastal", "Desert", "Highland", "Night", "River", "Valley")):
        for j, state in enumerate(("Draft", "Approved", "Published")):
            folder = ("Notes", "Exports", "Archive")[j]
            name = f"Orbit — {region} landscape portfolio — contact sheet review — {state}.md"
            path = root/folder/name
            path.write_text(f"# {region} landscapes\n\n{state}\n\n" + "Frames\n"*int(10+2*i+6*j), encoding="utf-8")
            timestamp = 1760044800 + 137129*i + 40121*j
            os.utime(path, (timestamp, timestamp))


def capture(probe, out, scene, images):
    width, height, theme, count = SCENES[scene]
    with tempfile.TemporaryDirectory(dir=ROOT/"out", prefix="demo-") as tmp:
        # Use real, descriptive ancestors in place of random temporary
        # directory names when a wide breadcrumb trail is visible.
        workspace = Path(tmp)
        if scene in ("selection", "folders"):
            workspace /= "Earth observations/Photo library/Editorial projects/Mission 74/October 2025"
        studio = workspace/"Workspace"/"Studio"
        studio.mkdir(parents=True)
        sample_project(studio, images)
        if scene == "folders":
            for name in PHOTOS:
                filename = name + ".jpg"
                shutil.copy2(studio/"Orbit/Frames"/filename, studio/"Orbit/Archive/Frames"/filename)
        if scene == "selection":
            for i, folder in enumerate(sorted((studio/"Orbit").iterdir())):
                stamp = 1760173200 + 6311*i
                os.utime(folder, (stamp, stamp))
        target = "Orbit" if scene=="search" else "Orbit/Frames"
        subprocess.run([probe, "--headless-daemon", "--no-settings", "--shot", scene, "--scene", scene,
                        "--"+theme, "--width", str(width), "--height", str(height), target],
                       cwd=studio, check=True, timeout=90)
        shots = list(studio.glob(scene+"-*.png"))
        if len(shots)!=count:
            raise RuntimeError(f"Expected {count} {scene} captures, found {len(shots)}")
        for image in shots:
            shutil.copyfile(image, out/image.name)
        if scene=="copy":
            chosen = studio/"Orbit/Selects"
            if not (chosen/"Airglow (2).jpg").is_file() or (chosen/"Archipelago (2).jpg").exists():
                raise RuntimeError("The chosen name conflict policies were not applied")
    print(f"{scene}  {count} frames", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT/"out/showcase")
    parser.add_argument("--probe", type=Path)
    parser.add_argument("--photos", type=Path, default=space_photos.DEST)
    parser.add_argument("--scenes", nargs="+", choices=SCENES, default=tuple(SCENES))
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(exist_ok=True, parents=True)
    probe = args.probe
    if not probe:
        probe = out/("tour.exe" if os.name=="nt" else "tour")
        build_probe.build(ROOT, "showcase", probe)
    space_photos.DEST = args.photos.resolve()
    space_photos.DEST.mkdir(exist_ok=True, parents=True)
    data = json.loads((ROOT/"tests/space_photos.json").read_text(encoding="utf-8"))
    index = {int(entry["name"][:2]):entry for entry in data}
    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(space_photos.fetch, (index[number] for number in PHOTOS.values())))
    images = {n:space_photos.DEST/index[n]["name"] for n in PHOTOS.values()}
    for name in args.scenes:
        capture(probe.resolve(), out, name, images)


if __name__=="__main__":
    main()
