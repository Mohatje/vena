"""Exercise the optional Windows video adapter directly and through the UI.

Usage: python tests/video_tiles.py path/to/Harepath.exe
Requires Pillow and imageio-ffmpeg. All files are generated in a new directory.
"""
from concurrent.futures import ThreadPoolExecutor
import ctypes as C
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

import imageio_ffmpeg
from PIL import Image, ImageOps

from media_render import quadrants, test_video


class Meta(C.Structure):
    _fields_ = [
        ("width", C.c_uint64),
        ("height", C.c_uint64),
        ("orientation", C.c_uint32),
        ("error", C.c_uint32),
    ]


def cases(root):
    def ff(*args):
        subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-nostdin", "-v", "error", *args],
                       timeout=30, check=True)

    for i, size in enumerate([(320, 180), (320, 180), (1920, 1080), (354, 640), (3840, 2160)]):
        image = quadrants(*size)
        if i % 2:
            image = ImageOps.mirror(image)
        source = root / f"source-{i}.png"
        image.save(source)
        video = root / f"vidéo 漢字 {i}.mp4"
        # Include B frames, different aspect ratios and an audio-first file.
        audio = ["-f", "lavfi", "-i", "anullsrc=r=44100:cl=mono",
                 "-map", "1:a", "-map", "0:v", "-t", "0.5", "-c:a", "aac"]
        ff("-loop", "1", "-i", source, *(audio if i == 3 else ["-an"]),
           "-frames:v", "6", "-c:v", "libx264", "-bf", "2", "-threads", "2",
           "-colorspace", "bt709", "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
           "-color_range", "tv", *(["-movflags", "faststart"] if i % 2 == 0 else []), video)
        yield video, image, 1
        if i == 0:
            for angle, orientation in ((90, 8), (180, 3), (270, 6)):
                rotated = root / f"angle {angle}.mov"
                ff("-display_rotation:v:0", str(angle), "-i", video, "-c", "copy", rotated)
                yield rotated, image, orientation


def check(exe, root):
    runtime = exe.parent / "HarepathVideo"
    dll = C.WinDLL(str(runtime / "HarepathVideo.dll"), winmode=0x100 | 0x800)
    tile = dll.video_tile_v1
    tile.argtypes = [C.c_wchar_p, C.c_uint32, C.c_void_p, C.POINTER(Meta)]
    tile.restype = C.c_int
    close = dll.close_video_v1
    close.argtypes = []
    close.restype = None

    def frame(case, edge=96):
        path, reference, rotation = case
        meta = Meta()
        n = edge * edge * 4
        buf = (C.c_ubyte * (n + 16))()
        C.memset(buf, 0x5C, len(buf))
        assert tile(str(path), edge, buf, C.byref(meta)) == 1, (path, edge)
        w, h = reference.size
        d = max(w, h)
        if d > edge:
            w, h = (w * edge + d // 2) // d, (h * edge + d // 2) // d
        assert (meta.width, meta.height, meta.orientation, meta.error) == (w, h, rotation, 0), (
            path, meta.width, meta.height, meta.orientation, meta.error)
        raw = bytes(buf)
        assert raw[n:] == bytes([0x5C]) * 16
        result = Image.frombytes("RGBA", (w, h), raw[:w*h*4])
        for x, y in ((1, 1), (3, 1), (1, 3), (3, 3)):
            rgb = reference.getpixel((x * reference.width // 4, y * reference.height // 4))
            pixel = result.getpixel((x*w//4, y*h//4))
            assert pixel[3] == 255 and max(abs(a-b) for a,b in zip(pixel, rgb)) < 14, (path, pixel, rgb)
        return raw[:w*h*4]

    try:
        caseset = list(cases(root))
        expected = [frame(c) for c in caseset]
        for c in caseset:
            frame(c, 37)
            frame(c, 384)
        clip = caseset[0][0]
        truncated = root / "truncated.mp4"
        truncated.write_bytes(clip.read_bytes()[:64])
        wrong = root / "picture.mov"
        shutil.copyfile(root / "source-0.png", wrong)
        empty = root / "empty.mp4"
        empty.touch()
        for path, edge in ((clip, 0), (clip, 385), (empty, 96), (wrong, 96),
                           (truncated, 96), (root / "gone.mp4", 96), (root, 96)):
            buf = C.create_string_buffer(384 * 384 * 4)
            assert not tile(str(path), edge, buf, C.byref(Meta())), (path, edge)
        # Exact output is required across different clips sharing encoder
        # settings, concurrent calls, idle disposal and a complete shutdown.
        with ThreadPoolExecutor(12) as pool:
            got = list(pool.map(frame, caseset * 18))
        assert got == expected * 18
        time.sleep(2.2)
        assert frame(caseset[0]) == expected[0]
        close()
        assert frame(caseset[-1]) == expected[-1]
    finally:
        close()

    # Direct checks can't detect fallback or orientation bugs in the host.
    for folder, include_pack in (("normal", True), ("missing-adapter", False)):
        target = root / folder
        target.mkdir()
        standalone = exe if include_pack else target / "Harepath.exe"
        if not include_pack:
            shutil.copyfile(exe, standalone)
        test_video(standalone, target)


if __name__ == "__main__":
    if sys.platform != "win32" or len(sys.argv) != 2:
        raise SystemExit("Usage on Windows: python tests/video_tiles.py path/to/media/Harepath.exe")
    with tempfile.TemporaryDirectory(prefix="harepath-video-") as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
    print("Video adapter, pixel identity, lifetime, orientation and Windows fallback passed")
