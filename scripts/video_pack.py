"""Build the opt-in Windows H.264 adapter. The ordinary build never calls this."""
import argparse
import ctypes
import json
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
RELEASE = "ffmpeg-9.1"
TARBALL = RELEASE + ".tar.xz"
SHA = "1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433"
NV_HEADERS = "c69278340ab1d5559c7d7bf0edf615dc33ddbba7"
NV_SHA = "0d06ccc7410671e8ea075f29abb7c1f6c793574d8c768dc1bc96b142797b6628"
DOWNLOADS = [
    ("https://codeload.github.com/FFmpeg/nv-codec-headers/tar.gz/" + NV_HEADERS, NV_SHA, "headers"),
    ("https://repo.msys2.org/mingw/ucrt64/mingw-w64-ucrt-x86_64-pkgconf-1~3.0.11-2-any.pkg.tar.zst",
     "68c157c7c19f9015b6b0b65cfef16046da6dd628aea816e2cdfe385b710263ad", "pkgconf"),
    ("https://ffmpeg.org/releases/" + TARBALL, SHA, "source"),
    ("https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/"
     "llvm-mingw-20261215-ucrt-x86_64.zip",
     "3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797", "compiler"),
    ("https://repo.msys2.org/msys/x86_64/make-4.4.1-3-x86_64.pkg.tar.zst",
     "af0bdba17f06fe037f0194069adaa31a8fe45f1a11381501896aea1fae37bd5d", "tools"),
    ("https://repo.msys2.org/mingw/ucrt64/mingw-w64-ucrt-x86_64-nasm-3.02-1-any.pkg.tar.zst",
     "e60cf678bedee3d6c9a9264f8dec5897520e5ff7e3ae80c2b90b2628c5f51d58", "asm"),
]
LIBS = {"avutil": 61, "avcodec": 63, "avformat": 63}


def verify(file, expected):
    if sha256(file.read_bytes()).hexdigest() != expected:
        raise SystemExit(f"Unexpected digest for {file}")


def prepare(here):
    """Unpack pinned build tools into the project only. Requires Git for Windows."""
    here.mkdir(exist_ok=True, parents=True)
    for url, digest, member in DOWNLOADS:
        archive = here / url.rsplit("/", 1)[-1]
        if not archive.is_file():
            if (ROOT / archive.name).is_file():
                shutil.copyfile(ROOT / archive.name, archive)
            else:
                subprocess.run(["curl.exe", "--fail", "--location", "--retry", "3",
                                "--output", archive, url], check=True)
        verify(archive, digest)
        if not (here / member).is_dir():
            with tempfile.TemporaryDirectory(dir=here) as work:
                contents = Path(work) / member
                contents.mkdir()
                subprocess.run(["tar.exe", "-xf", archive, "-C", contents], check=True)
                contents.rename(here / member)
    bash = Path(os.environ["ProgramFiles"]) / "Git/usr/bin/bash.exe"
    if not bash.is_file():
        raise SystemExit("Install Git for Windows before building the optional libraries.")
    env = {**os.environ, "PATH": str(bash.parent) + os.pathsep + os.environ["PATH"]}
    subprocess.run([bash, "--noprofile", "--norc", (ROOT / "scripts/ffmpeg.sh").as_posix()],
                   cwd=here, env=env, check=True)
    print("Video prefix", here / "ffmpeg-install")


def make_pack(prefix, dest):
    """Keep the upstream libraries separate, replaceable and accompanied by source."""
    archive = prefix.parent / TARBALL
    verify(archive, SHA)
    headers = prefix.parent / NV_HEADERS
    verify(headers, NV_SHA)
    licenses = prefix.parent / "source" / RELEASE
    if not dest.resolve().is_relative_to(dest.parent.resolve()):
        raise SystemExit("Choose an output without a redirected HarepathVideo directory")
    dest.mkdir(exist_ok=True, parents=True)
    source = dest / "Source"
    source.mkdir(exist_ok=True)
    if source.resolve().parent != dest.resolve():
        raise SystemExit("Unexpected source directory")
    configuration = ""
    for lib, abi in LIBS.items():
        dll = prefix / "bin" / f"{lib}-{abi}.dll"
        # LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32
        module = ctypes.CDLL(str(dll), winmode=0x900)
        license_id = getattr(module, lib + "_license")
        license_id.restype = ctypes.c_char_p
        if license_id() != b"LGPL version 2.1 or later":
            raise SystemExit(f"Expected LGPL 2.1+ build of {lib}")
        flags = getattr(module, lib + "_configuration")
        flags.restype = ctypes.c_char_p
        actual = flags().decode("utf-8")
        if (configuration and actual != configuration) or "--disable-network" not in actual.split():
            raise SystemExit("Expected a matching offline build")
        configuration = actual
        shutil.copyfile(dll, dest / dll.name)
    (source / "configuration.txt").write_text(configuration + "\n", encoding="utf-8")
    shutil.copyfile(archive, source / archive.name)
    shutil.copyfile(headers, source / headers.name)
    include = prefix.parent / "headers" / ("nv-codec-headers-" + NV_HEADERS) / "include/ffnvcodec"
    notices = []
    for header in sorted(include.glob("*.h")):
        text = header.read_text(encoding="utf-8").split("*/", 1)[0]
        if "Permission is hereby granted" not in text:
            raise SystemExit(f"Unexpected license for {header}")
        notices.append(f"{header.name}\n{text}*/\n")
    if len(notices) != 5:
        raise SystemExit("Missing interface headers")
    (dest / "nv-codec-headers-NOTICES.txt").write_text("\n".join(notices), encoding="utf-8")
    for name in ("COPYING.LGPLv2.1", "LICENSE.md"):
        shutil.copyfile(licenses / name, dest / ("FFmpeg-" + name))
    for file in ("native/video_pack.c", "native/video_assist.h", "native/video_scale.h",
                 "native/video_color.h", "native/scale_nv12.cu", "native/win.h", "native/bridge.h",
                 "scripts/ffmpeg.sh", "scripts/video_pack.py", "LICENSE"):
        (source / file).parent.mkdir(exist_ok=True)
        shutil.copyfile(ROOT / file, source / file)
    (dest / "README.txt").write_text(
        "Harepath uses libraries from the FFmpeg project under the GNU LGPL version 2.1 or later.\n"
        "FFmpeg 9.1 is copyright the FFmpeg developers. https://ffmpeg.org/\n"
        "The three FFmpeg DLLs are unmodified builds. You can replace these DLLs with\n"
        "compatible builds or remove this directory to use the Windows decoder.\n"
        "See FFmpeg-COPYING.LGPLv2.1 and FFmpeg-LICENSE.md for the terms and warranty.\n"
        "NVDEC support uses the MIT-licensed nv-codec-headers from the FFmpeg project.\n"
        "The Source file named " + NV_HEADERS + "\n"
        "is their original tar.gz archive. No NVIDIA driver or CUDA toolkit is included.\n"
        "Set HAREPATH_VIDEO_CPU=1 before launch to disable GPU video decoding.\n"
        "Source includes the complete upstream archive, configure flags, build scripts\n"
        "and the MIT-licensed adapter. To reproduce it in a fresh directory, with\n"
        "Python 3, Git for Windows, Clang with the NVPTX target and the Windows SDK on the build machine,\n"
        "run the following commands in Source. The first uses local tools in out/.\n"
        "  python scripts/video_pack.py --prepare\n"
        "  python scripts/video_pack.py --prefix out/video-codec/ffmpeg-install --output out/Harepath.exe\n",
        encoding="utf-8")
    with tempfile.TemporaryDirectory(dir=dest) as work:
        adapter = Path(work) / "HarepathVideo.dll"
        # Clang can emit the small, original sampler directly. Its source
        # only uses arithmetic and compiler intrinsics, no CUDA toolkit.
        cc = os.environ.get("BLOOD_CC", "clang.exe")
        ptx = Path(work) / "scale.ptx"
        subprocess.run([cc, "-x", "cuda", "--cuda-gpu-arch=sm_52", "-nocudainc", "-nocudalib",
                        "--cuda-device-only", "-O3", "-S", ROOT / "native/scale_nv12.cu", "-o", ptx],
                       check=True, cwd=work)
        lines = ptx.read_text(encoding="utf-8").splitlines(keepends=True)
        (Path(work) / "sample_ptx.h").write_text(
            "static const char scale_ptx[]=\n" + "\n".join(map(json.dumps, lines)) + ";\n", encoding="ascii")
        subprocess.run([cc, "-std=c23", "-D_WIN32_WINNT=0x0A00",
                        "-DUNICODE", "-D_UNICODE", "-DCOBJMACROS", "-Wall", "-Wextra", "-Werror",
                        "-O3", "-shared", "-I" + str(prefix / "include"), "-I" + str(include.parent),
                        "-I" + work, ROOT / "native/video_pack.c",
                        *[prefix / "bin" / (lib + ".lib") for lib in LIBS], "-o", adapter],
                       check=True, cwd=work)
        shutil.copyfile(adapter, dest / adapter.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", action="store_true", help="Download and build the pinned FFmpeg libraries")
    mode.add_argument("--prefix", type=Path, help="Local install prefix produced by --prepare")
    parser.add_argument("--output", type=Path, help="Where the Windows program will be built")
    options = parser.parse_args()
    if options.prepare:
        prepare(ROOT / "out/video-codec")
    elif options.output:
        make_pack(options.prefix.resolve(), options.output.resolve().parent / "HarepathVideo")
    else:
        parser.error("--prefix requires --output")
