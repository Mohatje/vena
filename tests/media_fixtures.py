"""Generate real encoded benchmark inputs in a NEW project-private directory."""
import argparse
from collections import Counter
import concurrent.futures
import csv
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import time

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / ".local" / "fixtures"
PNG = {2, 9, 15, 23, 31, 39, 42, 48, 50, 64, 69, 75, 82, 91}
WEBP = {5, 25, 45, 65, 85}
VIDEO = 12


def photo(i, large=False):
    """Use reproducible RGB test signals. Never read a user's photo library."""
    slot = i % 100
    ext = "jpg"
    if large:
        w, h = (6000, 4000) if i % 2 else (4032, 3024)
    elif slot in PNG:
        ext = "png"
        w, h = ((640, 480), (960, 540), (480, 480))[i % 3]
    elif slot in WEBP:
        ext = "webp"
        w, h = 720, 480
    elif slot == 59:
        w, h = 4032, 3024
    elif slot in (6, 40, 78):
        w, h = 3840, 2160
    else:
        w, h = ((960, 640), (640, 480), (1280, 720), (1920, 1080), (800, 600))[i % 5]
    if i % 4 == 2:
        w, h = h, w
    rng = np.random.default_rng(41373 + i)
    # Independent color fields and texture for every item. The lossless
    # workload mixes solid regions with high-frequency edges like UI captures.
    bw, bh = (i % 24 + 14, i % 18 + 9) if ext == "png" else (160, 96)
    base = rng.integers(0, 256, size=(bh, bw, 3), dtype=np.uint8)
    pattern = Image.fromarray(base).resize((w, h), Image.Resampling.NEAREST if ext == "png" else Image.Resampling.BILINEAR)
    if ext == "jpg" and i % 5 != 0:
        data = np.asarray(pattern).copy()
        # Modest grain increases the entropy cost in the JPEG decoder.
        noise = rng.integers(0, 15, size=(h, w), dtype=np.uint8)
        for channel in range(3):
            data[:, :, channel] ^= noise
        pattern = Image.fromarray(data)
    if i % 7 == 2 and ext == "png":
        pattern.putalpha(160)
    return pattern, ext, w, h


def write_one(args):
    folder, large, videos, i = args
    if not large and i % 100 == VIDEO and videos:
        path = folder / f"Frame {i:06}.mp4"
        (folder.parent / "clips" / f"{i//100:06}.mp4").rename(path)
        w, h = 640, 360
    else:
        im, ext, w, h = photo(i, large)
        path = folder / f"Frame {i:06}.{ext}"
        with path.open("xb") as f:
            if ext == "jpg":
                exif = Image.Exif()
                exif[274] = (1, 6, 3, 8, 2, 4, 5, 7)[i % 8] if i % 3 == 0 else 1
                im.save(f, "JPEG", quality=83, progressive=(i % 29 == 0 and not large), exif=exif)
            elif ext == "png":
                im.save(f, "PNG", compress_level=2)
            else:
                im.save(f, "WEBP", quality=80, method=1)
    data = path.read_bytes()
    return path.name, w, h, len(data), sha256(data).hexdigest()


def generate(count, large, workers, videos):
    if not (1 <= count <= 100000):
        raise SystemExit("Use 1 to 100000 files.")
    if not BASE.resolve().is_relative_to(ROOT):
        raise SystemExit("Fixture location is outside this project.")
    BASE.mkdir(parents=True, exist_ok=True)
    tag = ("camera-" if large else "media-") + str(count)
    root = BASE / tag
    if root.exists():
        raise SystemExit(f"Select a new count or move the old fixture first. {root}")
    if shutil.disk_usage(BASE).free < (count*(8000000 if large else 520000) + 2**30):
        raise SystemExit("Insufficient free space for this workload.")
    folder = root / "Library"
    folder.mkdir(parents=True, exist_ok=False)
    if videos and not large and count > VIDEO:
        import imageio_ffmpeg
        clips = root / "clips"
        clips.mkdir()
        seconds = (count-VIDEO+99)//100
        subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-nostdin", "-v", "error", "-f",
                        "lavfi", "-i", f"testsrc2=size=640x360:rate=12:duration={seconds}",
                        "-an", "-c:v", "libx264", "-threads", "2", "-preset", "veryfast",
                        "-g", "12", "-keyint_min", "12", "-sc_threshold", "0", "-bf", "0",
                        "-f", "segment", "-segment_time", "1", "-reset_timestamps", "1",
                        str(clips / "%06d.mp4")], check=True)
        assert len(list(clips.iterdir())) == seconds
    start = time.monotonic()
    size = 0
    seen = set()
    formats = Counter()
    with (root/"manifest.csv").open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["filename", "width", "height", "bytes", "sha256"])
        with concurrent.futures.ProcessPoolExecutor(max_workers=workers) as pool:
            jobs = ((folder, large, videos, i) for i in range(count))
            for n, result in enumerate(pool.map(write_one, jobs, chunksize=8), 1):
                writer.writerow(result)
                seen.add(result[4])
                formats[result[0].split(".")[-1]] += 1
                size += result[3]
                if n % 2500 == 0 or n == count:
                    stream.flush()
                    print(n, round(time.monotonic()-start,1), size, flush=True)
    assert len(seen) == count and len(list(folder.iterdir())) == count
    print(tag, formats, "distinct", len(seen), "bytes", size, flush=True)


def subsets(count):
    """Match the first screen byte for byte as directory size changes."""
    source=BASE/f"media-{count}"
    dst=BASE/"subsets"
    if not source.resolve().is_relative_to(ROOT) or not dst.resolve().is_relative_to(ROOT):
        raise SystemExit("Use only generated fixtures inside this project.")
    if dst.exists():
        raise SystemExit("Subsets already exist.")
    with (source/"manifest.csv").open(newline="",encoding="utf-8") as file:
        rows=list(csv.DictReader(file))
    assert len(rows)==count
    for name,picks in [(str(n),rows[:n]) for n in (100,1000,10000) if n<count]+[
                       ("videos",[r for r in rows if r["filename"].endswith(".mp4")])]:
        if not picks:
            continue
        folder=dst/name/"Library"
        folder.mkdir(parents=True)
        for row in picks:
            file=source/"Library"/row["filename"]
            if file.is_symlink() or file.resolve().parent!=(source/"Library").resolve():
                raise SystemExit("Unexpected file in manifest.")
            try:
                os.link(file,folder/file.name)
            except OSError:
                shutil.copyfile(file,folder/file.name)
        print(name,len(picks),"files")


def focused(count, kind):
    """Video-only library and high-memory stress cases."""
    limit = 50000 if kind == "clips" else 1000
    if not BASE.resolve().is_relative_to(ROOT) or not 1 <= count <= limit:
        raise SystemExit(f"Use 1 to {limit} inputs in the project's fixtures folder.")
    BASE.mkdir(parents=True, exist_ok=True)
    if shutil.disk_usage(BASE).free < count*(500000 if kind == "clips" else 3000000) + 2**30:
        raise SystemExit("Insufficient free space for this workload.")
    name = f"{kind}-{count}"
    root = BASE/name
    folder = root/"Library"
    width, height = (1280,720) if kind == "clips" else (3840,2160)
    if root.exists():
        raise SystemExit(f"Select a new count or move the old fixture first. {root}")
    folder.mkdir(parents=True)
    if kind in {"uhd", "clips"}:
        import imageio_ffmpeg
        subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-nostdin", "-v", "error", "-f",
                        "lavfi", "-i", f"testsrc2=size={width}x{height}:rate=8:duration={count}",
                        "-an", "-c:v", "libx264", "-threads", "6", "-preset", "veryfast",
                        "-g", "8", "-keyint_min", "8", "-sc_threshold", "0", "-bf", "2",
                        "-f", "segment", "-segment_time", "1", "-reset_timestamps", "1",
                        str(folder/"Clip %06d.mp4")],check=True)
    else:
        for i in range(count):
            rgb=np.random.default_rng(i).integers(0,256,(216,384,3),dtype=np.uint8)
            im=Image.fromarray(rgb).resize((3840,2160),Image.Resampling.NEAREST)
            if i%2:im.putalpha(187)
            im.save(folder/f"Screen {i:06}.png",compress_level=2)
    seen=set()
    size=0
    with (root/"manifest.csv").open("x", encoding="utf-8", newline="") as stream:
        writer=csv.writer(stream)
        writer.writerow(["filename", "width", "height", "bytes", "sha256"])
        for path in sorted(folder.iterdir()):
            data=path.read_bytes()
            digest=sha256(data).hexdigest()
            writer.writerow([path.name,width,height,len(data),digest])
            seen.add(digest)
            size+=len(data)
    assert len(seen)==count
    print(name,len(seen),"distinct inputs,",size,"bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--count", type=int, default=1000)
    group=parser.add_mutually_exclusive_group()
    group.add_argument("--camera", action="store_true")
    group.add_argument("--subsets", action="store_true",help="compare subsets of a previously generated mixed folder")
    group.add_argument("--clips", action="store_true",help="1280 × 720 H.264 clips")
    group.add_argument("--uhd", action="store_true",help="3840 × 2160 H.264 clips")
    group.add_argument("--screens", action="store_true",help="3840 × 2160 PNGs")
    parser.add_argument("--no-video", action="store_true")
    parser.add_argument("--workers", type=int, default=4, choices=range(1,9))
    args = parser.parse_args()
    if args.subsets:
        subsets(args.count)
    elif args.clips or args.uhd or args.screens:
        focused(args.count, "clips" if args.clips else "uhd" if args.uhd else "screens")
    else:
        generate(args.count, args.camera, args.workers, not args.no_video)
