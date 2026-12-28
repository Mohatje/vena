"""Fetch only the pinned Blood distribution and Linux graphics runtime for a CI job."""
from hashlib import sha256
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tarfile
import zipfile

BLOOD = "0.0.22"
ASSETS = {
    "win32": ("windows-x86_64.zip", "52292dd17861f8f33edab7b8f395e52487d184c5da01c6e2392d2cb2132cfbff"),
    "linux": ("linux-x86_64.tar.gz", "f2189452575967f00d754e8a9c67dc6a915f9d8e8110b65514dcf52547e20b7b"),
    "darwin": ("macos-arm64.tar.gz", "c25990eff1787df0a1be04a66173f5f46c32d0c9c90766ec3b28a70d6f17d5c4"),
}
WGPU = "29.0.1.1"
GPU_SHA = "95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a"


def fetch(repository, tag, asset, expected, target):
    target.mkdir(exist_ok=False, parents=True)
    file = target.parent / asset
    url = f"https://github.com/{repository}/releases/download/v{tag}/{asset}"
    subprocess.run(["curl", "--fail", "--show-error", "--silent", "--location", "--retry", "4",
                    "--proto", "=https", "--proto-redir", "=https", "-o", file, url], check=True)
    digest = sha256()
    with file.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    if digest.hexdigest() != expected:
        raise RuntimeError(f"Digest mismatch for {asset}")
    if file.suffix == ".zip":
        with zipfile.ZipFile(file) as archive:
            archive.extractall(target)
    else:
        with tarfile.open(file) as archive:
            archive.extractall(target, filter="data")
    print(f"Verified {asset} {expected}", flush=True)


def append(out, value):
    with open(os.environ[out], "a", encoding="utf-8") as file:
        print(value, file=file)


def main():
    if platform.machine().lower() not in (("arm64",) if sys.platform=="darwin" else ("amd64","x86_64")):
        raise SystemExit(f"Unsupported architecture {platform.machine()}")
    temp = Path(os.environ["RUNNER_TEMP"]) / "harepath-sdk"
    suffix, digest = ASSETS[sys.platform]
    fetch("anomalyco/blood", BLOOD, f"blood-{BLOOD}-{suffix}", digest, temp/"blood")
    if sys.platform == "win32":
        exe, = (temp/"blood").glob("**/bin/blood.exe")
    else:
        exe = temp/"blood/blood"
        exe.chmod(0o755)
    append("GITHUB_PATH", exe.parent)
    if sys.platform == "linux":
        fetch("gfx-rs/wgpu-native", WGPU, "wgpu-linux-x86_64-release.zip", GPU_SHA, temp/"wgpu")
        lib, = (temp/"wgpu").glob("**/lib/libwgpu_native.so")
        prefix = lib.parent.parent
        if not (prefix/"include/webgpu/webgpu.h").is_file():
            raise SystemExit("wgpu-native headers missing")
        append("GITHUB_ENV", f"WGPU_PREFIX={prefix}")
        append("GITHUB_PATH", "/usr/lib/llvm-20/bin")
        append("GITHUB_ENV", "BLOOD_CC=/usr/lib/llvm-20/bin/clang")
    elif sys.platform == "win32":
        clang = Path(os.environ["ProgramFiles"]) / "LLVM/bin/clang.exe"
        if not clang.exists():
            raise SystemExit("Install LLVM with lld and the MSVC toolchain")
        append("GITHUB_PATH", clang.parent)
        append("GITHUB_ENV", f"BLOOD_CC={clang}")
    else:
        append("GITHUB_ENV", f"BLOOD_CC={shutil.which('clang')}")
    subprocess.run([exe, "--version"], check=True)


if __name__ == "__main__":
    main()
