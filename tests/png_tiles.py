"""Differential checks for Harepath's bounded PNG thumbnail path.

Exercise the zlib and filter layers without depending on an encoder's choice
of scanline predictors, then compare to direct integer pixel coverage.
"""
import ctypes
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
WINDOWS = sys.platform == "win32"


def predict(f, left, up, corner):
    if f == 4:
        neighbors = left, up, corner
        return min(neighbors, key=lambda x: abs(left + up - corner - x))
    return (0, left, up, (left + up) // 2)[f]


def filtered(pixels, sw, sh, channels, pattern):
    row = sw * channels
    old = bytes(row)
    data = bytearray()
    for y in range(sh):
        line = pixels[y * row:(y + 1) * row]
        f = pattern[y % len(pattern)]
        data.append(f)
        for k, value in enumerate(line):
            x = k - channels
            p = predict(f, line[x] if x >= 0 else 0, old[k], old[x] if x >= 0 else 0)
            data.append((value - p) % 256)
        old = line
    return data


def samples():
    rng = random.Random(871532)
    # Includes Sub followed by Sub, Up, Average and Paeth. Some rows recur.
    patterns = [(1, 1, 4, 1, 3, 0), (2, 1, 2, 2), (0, 4, 3, 2, 1), (4,), (1,)]
    for channels in [3, 4]:
        for i, (sw, sh, w, h) in enumerate([(1, 1, 1, 1), (2, 1, 1, 1), (7, 11, 3, 2),
                                           (41, 29, 13, 17), (119, 87, 42, 23),
                                           (257, 186, 47, 29), (8192, 6, 384, 3),
                                           (13, 2801, 7, 384)]):
            row = sw * channels
            pixels = bytearray(rng.randbytes(sh * row))
            if i == 1 and channels == 4:
                pixels = bytearray([255, 0, 0, 0, 0, 173, 255, 255])
            if i > 1:
                for y in range(1, sh, 3):
                    pixels[y * row:(y + 1) * row] = pixels[(y - 1) * row:y * row]
            raw = filtered(pixels, sw, sh, channels, patterns[i % len(patterns)])
            for j, (level, strategy) in enumerate([(0, zlib.Z_DEFAULT_STRATEGY),
                                                   (2, zlib.Z_DEFAULT_STRATEGY), (4, zlib.Z_FIXED)]):
                z = zlib.compressobj(level, zlib.DEFLATED, 15, 8, strategy)
                at = len(raw) // 2
                encoded = z.compress(raw[:at])
                if j == 2:
                    encoded += z.flush(zlib.Z_SYNC_FLUSH)
                encoded += z.compress(raw[at:]) + z.flush()
                yield encoded, (sw, sh, channels, w, h), pixels, j == 0


def area(pixels, sw, sh, channels, w, h):
    # Direct overlap of the two integer grids, with no intermediate rounding.
    def overlap(x, a, b):
        start, end = x * a, (x + 1) * a
        return [(j, min(end, (j + 1) * b) - max(j * b, start))
                for j in range(start // b, (end - 1) // b + 1)]

    out = bytearray()
    for y in range(h):
        rows = overlap(y, sh, h)
        for x in range(w):
            cols = overlap(x, sw, w)
            sums = [0, 0, 0]
            total = 0
            for j, dy in rows:
                for i, dx in cols:
                    pos = (j * sw + i) * channels
                    a = (pixels[pos+3] if channels == 4 else 255) * dx * dy
                    for k in range(3):
                        sums[k] += a * pixels[pos+k]
                    total += a
            out.extend((v + total // 2) // max(total, 1) for v in sums)
            out.append((total + sw * sh // 2) // (sw * sh))
    return bytes(out)


def check(libraries):
    decoders = []
    for path in libraries:
        func = ctypes.CDLL(path).harepath_png_tile
        func.argtypes = [ctypes.c_char_p, ctypes.c_size_t, *[ctypes.c_uint32]*5,
                         ctypes.c_void_p, ctypes.c_size_t]
        func.restype = ctypes.c_uint32
        decoders.append(func)
    count = 0
    for encoded, dims, pixels, fresh in samples():
        if fresh:
            expected = area(pixels, *dims)
        cap = len(expected)
        out = ctypes.create_string_buffer(cap)
        for decode in decoders:
            assert decode(encoded, len(encoded), *dims, out, cap) == 1, (dims, len(encoded))
            assert expected == out.raw, dims
            assert decode(encoded, len(encoded), *dims, out, cap-1) == 0
            for broken in (encoded[:-1], encoded[:len(encoded)//2], encoded + b"\0",
                           encoded[:-1] + bytes([encoded[-1] ^ 1])):
                assert decode(broken, len(broken), *dims, out, cap) == 0
        count += 1
    for decode in decoders:
        for raw in (b"\x05abc", b"\x00ab", b"\x00abcd"):
            encoded = zlib.compress(raw)
            assert decode(encoded, len(encoded), 1, 1, 3, 1, 1, out, cap) == 0
    print(f"{count} PNG streams matched exact area integration in both builds.")


def build(tmp, cc):
    flags = ["-shared", "-Xlinker", "/EXPORT:harepath_png_tile"] if WINDOWS else [
        "-dynamiclib" if sys.platform == "darwin" else "-shared", "-fPIC"]
    libraries = []
    for code, options in [("png", []), ("portable", ["-DHAREPATH_PNG_PORTABLE"])]:
        path = tmp / (code + (".dll" if WINDOWS else ".so"))
        subprocess.run([cc, "-O3", "-std=c23", "-Wall", "-Wextra", "-Werror",
                        *options, *flags, ROOT/"native/png_tile.c", "-o", path], cwd=tmp, check=True)
        libraries.append(path)
    subprocess.run([sys.executable, Path(__file__).resolve(), *libraries], check=True)


def sanitize(tmp, cc):
    exe = tmp / ("png.exe" if WINDOWS else "png")
    corpus = tmp / "filtered"
    with corpus.open("wb") as file:
        for encoded, dims, _, _ in samples():
            file.write(struct.pack("=6I", len(encoded), *dims))
            file.write(encoded)
    env, flags = os.environ.copy(), []
    if WINDOWS:
        resource = subprocess.check_output([cc, "-print-resource-dir"], text=True).strip()
        env["PATH"] = str(Path(resource) / "lib/windows") + os.pathsep + env["PATH"]
        flags = ["-fuse-ld=lld", "-fsanitize-trap=undefined"]
    subprocess.run([cc, "-O2", "-std=c23", "-fsanitize=address,undefined",
                    "-fno-sanitize-recover=all", *flags, ROOT/"native/png_tile.c",
                    ROOT/"tests/png_bounds.c", "-o", exe], cwd=tmp, check=True)
    subprocess.run([exe, corpus], env=env, check=True)


if __name__ == "__main__":
    if len(sys.argv) == 3:
        check(sys.argv[1:])
    else:
        (ROOT/"out").mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT/"out") as directory:
            task = sanitize if "--sanitize" in sys.argv else build
            task(Path(directory), os.environ.get("BLOOD_CC", "clang"))
