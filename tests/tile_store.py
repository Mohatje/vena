"""Exercise the real disk cache with small limits so both rings wrap in CI."""
from concurrent.futures import ThreadPoolExecutor
import ctypes as c
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
RECORDS = 64
START = 4096 + RECORDS * 48
# Exactly twenty 96x96 RGBA tiles. Also exercise the padding before a wrap.
LIMIT = START + 20 * 96 * 96 * 4
EXPORTS = ("harepath_tiles_open", "harepath_tiles_close", "harepath_tiles_forget",
           "harepath_tile_get", "harepath_tile_put")


def check(library):
    api = c.CDLL(str(library))
    u, n, b, q = c.c_uint32, c.c_size_t, c.c_void_p, c.c_uint64
    key = [q, b, n, q, q, u, u]
    api.harepath_tiles_open.argtypes = [b, n]
    api.harepath_tiles_open.restype = q
    api.harepath_tiles_close.argtypes = [q, u]
    api.harepath_tiles_forget.argtypes = [q, b, n]
    api.harepath_tiles_forget.restype = q
    api.harepath_tile_get.argtypes = [*key, b, n, b]
    api.harepath_tile_put.argtypes = [*key, u, u, b, n, q]
    folder = library.parent
    cache = folder/"test.bin"

    def path(p):
        raw = str(p).encode()
        return raw, len(raw)

    def start():
        token = api.harepath_tiles_open(*path(cache))
        assert token and not api.harepath_tiles_open(*path(cache))
        return token

    def stop(epoch, clear=False):
        assert api.harepath_tiles_close(epoch, clear)
        assert cache.stat().st_size <= LIMIT
        if clear:
            assert cache.stat().st_size == 0

    def pixels(i, side, alpha=True):
        data = bytearray(random.Random(974 + i).randbytes(4 * side**2))
        if not alpha:
            data[3::4] = bytes([i % 256]) * side**2
        return bytes(data)

    def record(epoch, i, stamp=100, size=610, w=96):
        directory = folder/("one" if i % 2 else "two")
        return (epoch, *path(directory/f"private-{i}-冬.png"), size, stamp, w, 96)

    def write(epoch, i, side=96, alpha=True, cost=0, box=96):
        data = pixels(i, side, alpha)
        return api.harepath_tile_put(*record(epoch, i, w=box), side, side, data, len(data), cost)

    def read(epoch, i, side=96, alpha=True, **version):
        buffer = c.create_string_buffer(version.get("w", 96) * 96 * 4)
        meta = (q * 3)()
        success = api.harepath_tile_get(*record(epoch, i, **version), buffer, len(buffer), meta)
        if success:
            assert tuple(meta) == (side, side, 0), (i, tuple(meta))
            assert buffer.raw[:4 * side**2] == pixels(i, side, alpha), i
        return success

    # Fill the byte ring repeatedly, with and without a short gap at the end.
    for side in (96, 93):
        epoch = start()
        for i in range(99):
            assert write(epoch, i, side) and read(epoch, i, side)
        assert not read(epoch, 0, side)
        stop(epoch)
        assert b"private-" not in cache.read_bytes()
        epoch = start()
        for i in range(79, 99):
            assert read(epoch, i, side)
        assert not read(epoch, 98, side, stamp=101)
        assert not read(epoch, 98, side, size=611)
        assert not read(epoch, 98, side, w=95)
        assert not write(epoch, 98, side)
        stop(epoch, clear=True)

    # Wrap the index first. Check that the oldest keys have been evicted.
    epoch = start()
    for i in range(172):
        assert write(epoch, i, 5, i % 3 == 0)
    stop(epoch)
    old = epoch
    epoch = start()
    assert not write(old, 999)
    assert not api.harepath_tiles_close(old, 1)
    for i in range(172):
        assert read(epoch, i, 5, i % 3 == 0) == (i >= 172 - RECORDS)
    changed = api.harepath_tiles_forget(epoch, *path(folder/"one"))
    assert changed and not write(epoch, 888)
    stop(changed)
    epoch = start()
    assert read(epoch, 170, 5, False) and not read(epoch, 171, 5)
    stop(epoch, clear=True)

    # A pass larger than the ring should retain expensive work. A recent
    # repeat, a more expensive item, another folder or a new scale may enter.
    epoch = start()
    for i in range(0, 40, 2):
        assert write(epoch, i, cost=7200)
    stop(epoch)
    epoch = start()
    assert not write(epoch, 80, cost=360)
    assert read(epoch, 0) and not read(epoch, 80)
    assert write(epoch, 80, cost=360) and not read(epoch, 0)
    assert write(epoch, 82, cost=9000) and not read(epoch, 2)
    assert write(epoch, 83, cost=360) and not read(epoch, 4)
    assert write(epoch, 84, cost=360, box=192) and not read(epoch, 6)
    assert read(epoch, 84, w=192) and not read(epoch, 84)
    stop(epoch, clear=True)

    # Concurrent writes and many more readers than independent Windows handles.
    with ThreadPoolExecutor(max_workers=24) as pool:
        epoch = start()
        assert all(pool.map(lambda i: write(epoch, i, 39, i % 2), range(RECORDS)))
        stop(epoch)
        epoch = start()
        assert all(pool.map(lambda i: read(epoch, i, 39, i % 2), list(range(RECORDS)) * 30))
        stop(epoch, clear=True)

    epoch = start()
    assert write(epoch, 0) and write(epoch, 1)
    stop(epoch)
    original = cache.read_bytes()
    for offset in (START + 16, 40):
        damaged = bytearray(original)
        damaged[offset] ^= 0x80
        cache.write_bytes(damaged)
        epoch = start()
        assert not read(epoch, 0)
        assert read(epoch, 1) == (offset >= START)
        assert write(epoch, 0)
        stop(epoch)
        epoch = start()
        assert read(epoch, 0)
        stop(epoch, clear=True)
    cache.write_bytes(original[:START+4])
    epoch = start()
    assert not read(epoch, 0)
    stop(epoch, clear=True)
    foreign = b"unrelated file" * 24
    cache.write_bytes(foreign)
    assert not api.harepath_tiles_open(*path(cache))
    assert cache.read_bytes() == foreign
    print("Tile storage passed wraparound, eviction, concurrency, version and corruption checks.")


def build_and_test():
    windows = sys.platform == "win32"
    flags = ["-dynamiclib" if sys.platform == "darwin" else "-shared"]
    if windows:
        for name in EXPORTS:
            flags.extend(["-Xlinker", "/EXPORT:" + name])
        flags.extend(["-D_WIN32_WINNT=0x0A00", "-DUNICODE", "-D_UNICODE", "-DCOBJMACROS",
                      ROOT/"native/windows.c", "-lshell32", "-lole32", "-luuid", "-ladvapi32",
                      "-luser32", "-lcomctl32"])
    else:
        flags.extend(["-fPIC", "-D_GNU_SOURCE", "-D_FILE_OFFSET_BITS=64", "-pthread",
                      ROOT/"native/posix.c", ROOT/"native/progress.c"])
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/"out") as tmp:
        library = Path(tmp)/("store.dll" if windows else "store.so")
        subprocess.run([os.environ.get("BLOOD_CC", "clang"), "-O2", "-std=c23", "-Wall",
                        "-Wextra", "-Werror", f"-DHAREPATH_TILE_RECORDS={RECORDS}u",
                        f"-DHAREPATH_TILE_BYTES={LIMIT}u", *flags, ROOT/"native/tile_store.c",
                        "-o", library], cwd=tmp, check=True)
        subprocess.run([sys.executable, Path(__file__).resolve(), library], check=True)


if __name__ == "__main__":
    if len(sys.argv) == 2:
        check(Path(sys.argv[1]))
    else:
        build_and_test()
