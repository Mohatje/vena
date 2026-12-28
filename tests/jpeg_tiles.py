"""Compare Harepath's reduced decoder to an independent full JPEG decode.

This exercises the fast path directly. The renderer tests separately cover
format fallbacks, orientations, thumbnail identity and the path to the GPU.
"""
from concurrent.futures import ThreadPoolExecutor
import ctypes
from io import BytesIO
import os
from pathlib import Path
import random
import statistics
import struct
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops, ImageStat

ROOT = Path(__file__).resolve().parents[1]


def examples():
    # Odd dimensions leave the bottom/right MCU only partly occupied.
    # The larger boxes exercise both sides of the four/six term cutoff.
    sizes = [(491, 369, 96), (641, 481, 96), (835, 601, 96), (1081, 1920, 96),
             (2049, 1375, 96), (3839, 1081, 96), (641, 481, 256), (845, 479, 256),
             (1023, 682, 256), (1025, 685, 256), (1643, 1081, 384), (1917, 1037, 384)]
    for index, (width, height, edge) in enumerate(sizes):
        rng = random.Random(9715+index)
        texture = Image.frombytes("RGB", (95, 55), rng.randbytes(95*55*3))
        texture = texture.resize((width, height), Image.Resampling.BICUBIC)
        for sub in range(4):
            photo = texture.convert("L") if sub == 3 else texture
            for progressive in ((False, True) if edge == 96 else (False,)):
                file = BytesIO()
                photo.save(file, "JPEG", quality=78+(index % 6)*3, subsampling=sub % 3,
                           optimize=bool(index % 2), progressive=progressive,
                           restart_marker_blocks=23 if index % 3 == 2 else 0)
                data = file.getvalue()
                with Image.open(BytesIO(data)) as original:
                    reference = original.convert("RGB")
                    reference.thumbnail((edge, edge), Image.Resampling.LANCZOS, reducing_gap=None)
                yield (data, photo.size, reference, (index, sub, progressive))


def load_decoder(library):
    api = ctypes.CDLL(str(library))
    decode = api.harepath_jpeg_tile
    decode.restype = ctypes.c_uint32
    decode.argtypes = [ctypes.c_char_p, ctypes.c_size_t, *[ctypes.c_uint32]*4,
                       ctypes.c_void_p, ctypes.c_size_t]

    return decode


def restarts(decode):
    # A full-color camera JPEG can restart its three DC predictors at
    # every row. Vary that interval without changing any coefficients.
    rng = random.Random(1471)
    photo = Image.frombytes("RGB", (81, 57), rng.randbytes(81*57*3))
    photo = photo.resize((1031, 773), Image.Resampling.BICUBIC)
    row = (photo.width+7)//8
    for target in ((48, 36), (96, 72), (256, 192)):
        expected = None
        cap = 4*target[0]*target[1]
        pixels = ctypes.create_string_buffer(cap)
        for period in (0, 1, 23, row, row*2, 65535):
            stream = BytesIO()
            photo.save(stream, "JPEG", quality=89, subsampling=0, optimize=True,
                       restart_marker_blocks=period)
            data = stream.getvalue()
            assert decode(data, len(data), *photo.size, *target, pixels, cap)
            if expected is None:
                expected = pixels.raw
            assert pixels.raw == expected, (period, target)
            if 0 < period <= row*2:
                at = data.index(b"\xff\xd0", data.index(b"\xff\xda"))
                for damaged in (data[:at+1], data[:at+1]+b"\xd1"+data[at+2:]):
                    assert not decode(damaged, len(damaged), *photo.size, *target, pixels, cap)


def test(library, portable=None):
    decode = load_decoder(library)
    restarts(decode)

    def render(item, decoder=decode):
        data, dimensions, reference, label = item
        size = reference.size
        cap = 4*size[0]*size[1]
        pixels = ctypes.create_string_buffer(cap+1)
        pixels[cap] = b"!"
        assert decoder(data, len(data), *dimensions, *size, pixels, cap) == 1, label
        assert pixels[cap] == b"!"
        assert pixels.raw[3:cap:4] == b"\xff"*(cap//4), label
        actual = Image.frombytes("RGBA", size, pixels.raw[:cap]).convert("RGB")
        difference = ImageStat.Stat(ImageChops.difference(actual, reference))
        error = statistics.mean(difference.mean)
        assert error < 6, (label, dimensions, error)
        return actual.tobytes(), error

    items = list(examples())
    expected = list(map(render, items))
    if portable:
        fallback = load_decoder(portable)
        restarts(fallback)
        assert [render(item, fallback) for item in items] == expected
        print(f"Checked {len(items)} JPEGs against the portable reconstruction path.")
    # Concurrent workers use independent Huffman tables and share only
    # geometry. Mixing rotations of this list also exercises slot collisions.
    with ThreadPoolExecutor(max_workers=8) as pool:
        for i in range(0, len(items), 11):
            assert list(pool.map(render, items[i:]+items[:i])) == expected[i:]+expected[:i]
    # Close to original scale, the full decoder keeps more fine detail.
    data, (w, h), _, _ = items[0]
    target = (w//2, h//2)
    cap = 4*target[0]*target[1]
    assert decode(data, len(data), w, h, *target, ctypes.create_string_buffer(cap), cap) == 0
    # At a 3x reduction only the sequential path has enough detail.
    target = (w//3, h//3)
    cap = 4*target[0]*target[1]
    for i, accepted in [(0, 1), (1, 0)]:
        data, dimensions, _, _ = items[i]
        assert decode(data, len(data), *dimensions, *target, ctypes.create_string_buffer(cap), cap) == accepted
    errors = [x[1] for x in expected]
    assert statistics.median(errors) < 1.5, errors
    for data, dimensions, reference, label in items:
        size = reference.size
        cap = 4*size[0]*size[1]
        pixels = ctypes.create_string_buffer(cap)
        for n in (0, 7, len(data)//3, len(data)-2):
            assert decode(data[:n], n, *dimensions, *size, pixels, cap) == 0, (label, n)
        assert decode(data, len(data), *dimensions, *size, pixels, cap-1) == 0
    print(f"Checked {len(items)} JPEGs against full decode, median channel error "
          f"{statistics.median(errors):.2f}, max {max(errors):.2f}.")


def build_and_test():
    windows = sys.platform == "win32"
    flags = ["-shared", "-Xlinker", "/EXPORT:harepath_jpeg_tile"] if windows else [
        "-dynamiclib" if sys.platform == "darwin" else "-shared", "-fPIC"]
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/"out") as tmp:
        libraries = []
        for name, options in [("tiles", []), ("portable", ["-DHAREPATH_JPEG_PORTABLE"])]:
            library = Path(tmp)/(name + (".dll" if windows else ".so"))
            subprocess.run([os.environ.get("BLOOD_CC", "clang"), "-O3", "-std=c23", "-Wall",
                            "-Wextra", "-Werror", *options, *flags, ROOT/"native/jpeg_tile.c",
                            "-o", library], cwd=tmp, check=True)
            libraries.append(library)
        # Keep both DLLs' lifetimes inside the child on Windows.
        subprocess.run([sys.executable, Path(__file__).resolve(), *libraries], check=True)


def sanitize():
    cc = os.environ.get("BLOOD_CC", "clang")
    windows = sys.platform == "win32"
    env = os.environ.copy()
    flags = []
    if windows:
        resource = subprocess.check_output([cc, "-print-resource-dir"], text=True).strip()
        env["PATH"] = str(Path(resource) / "lib/windows") + os.pathsep + env["PATH"]
        flags = ["-fuse-ld=lld", "-fsanitize-trap=undefined"]
    (ROOT / "out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / "out") as tmp:
        exe = Path(tmp) / ("jpeg.exe" if windows else "jpeg")
        sample = Path(tmp) / "images"
        with sample.open("wb") as file:
            for data, dims, reference, _ in examples():
                file.write(struct.pack("=5I", len(data), *dims, *reference.size))
                file.write(data)
        subprocess.run([cc, "-O2", "-std=c23", "-fsanitize=address,undefined",
                        "-fno-sanitize-recover=all", *flags, ROOT / "native/jpeg_tile.c",
                        ROOT / "tests/jpeg_bounds.c", "-o", exe], cwd=tmp, check=True)
        subprocess.run([exe, sample], env=env, check=True)


if __name__ == "__main__":
    if sys.argv[1:] == ["--sanitize"]:
        sanitize()
    elif len(sys.argv) in (2, 3):
        test(*map(Path, sys.argv[1:]))
    else:
        build_and_test()
