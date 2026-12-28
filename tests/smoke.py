"""Launch the built application against a temporary tree. No desktop input needed."""
from pathlib import Path
import argparse
import os
import re
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]


def verify_png(path, width, height):
    data = path.read_bytes()
    assert data.startswith(b"\x89PNG\r\n\x1a\n")
    assert struct.unpack_from(">II", data, 16) == (width, height)
    offset = 8
    compressed = bytearray()
    while offset < len(data):
        size, tag = struct.unpack_from(">I4s", data, offset)
        end = offset + size + 8
        assert zlib.crc32(data[offset+4:end]) == struct.unpack_from(">I",data,end)[0]
        if tag == b"IDAT":
            compressed.extend(data[offset+8:end])
        offset = end + 4
    assert tag == b"IEND" and offset == len(data)
    assert len(set(zlib.decompress(compressed))) > 16, "Flat image"
    return data


def run(exe, *args, threads=4):
    env = dict(os.environ, BLOOD_THREADS=str(threads))
    result = subprocess.run([exe, *args], cwd=ROOT, env=env, capture_output=True,
                            timeout=90, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    log = (result.stdout + result.stderr).decode("utf-8","replace")
    if result.returncode:
        raise AssertionError(f"{result.returncode} with {args}\n{log}")
    return log


def smoke(exe):
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="Harepath desktop ", dir=ROOT/"out") as tmp:
        base = Path(tmp)
        folder = base/"Documents"
        folder.mkdir()
        (folder/"One").mkdir()
        for i in range(64):
            name = f"résumé test {i}.txt" if i % 4 == 0 else f"document {i}.txt"
            (folder/name).write_text(f"Résumé number {i}\n", encoding="utf-8")
        log = run(exe, "--bench", folder)
        assert re.search(r"\bfiles=65 visible=65 matches=16\b",log), log
        previous = set()
        for scene,theme,w,h,threads in [
            ("list","dark",1200,750,1),
            ("split","dark",1200,750,2),
            ("grid","light",960,550,3),
            ("commands","dark",590,360,4),
            ("tabs","light",690,470,8),
        ]:
            png = base / f"{scene}.png"
            run(exe, "--headless-daemon", "--shot", png, "--"+theme,
                "--scene",scene,"--width",str(w),"--height",str(h),folder,threads=threads)
            data = verify_png(png,w,h)
            assert data not in previous
            previous.add(data)
        assert len(list(folder.iterdir())) == 65
    print("Release smoke passed with 65 entries, five layouts and 1, 2, 3, 4 and 8 workers.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("executable", type=Path)
    args = parser.parse_args()
    smoke(args.executable.resolve())
