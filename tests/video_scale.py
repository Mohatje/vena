"""Verify the NV12 GPU sampler against the *same* decoded frame on the CPU.

Windows only. Requires an NVDEC-capable NVIDIA device and a configured video
prefix (python scripts/video_pack.py --prepare). Builds a disposable adapter.
Optional arguments name directories of same-encoder H.264 MP4 files.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import ctypes
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from video_tiles import Meta, cases

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import video_pack  # noqa: E402

COUNTERS = r"""
__declspec(dllexport) volatile LONG exact, wrong, fallback;
__declspec(dllexport) void WINAPI wait_device(void) {
    if (assist.boot) WaitForThreadpoolWorkCallbacks(assist.boot,FALSE);
}"""

VERIFY = r"""if (gpu_sample(&assist.board.scale,f,edge,out,meta)) {
            uint8_t *ref=malloc(384*384*4);
            HarepathFileInfo info={0};
            int ok=0;
            if (ref && av_hwframe_transfer_data(d.local,f,0)>=0) {
                d.local->colorspace=f->colorspace;
                d.local->color_range=f->color_range;
                d.local->flags=f->flags;
                d.local->decode_error_flags=f->decode_error_flags;
                ok=planar(d.local,edge,ref,&info) && info.bytes==meta->bytes && info.stamp==meta->stamp &&
                    !memcmp(ref,out,info.stamp*info.bytes*4);
            }
            free(ref);
            if (ok) InterlockedIncrement(&exact); else InterlockedIncrement(&wrong);
            return ok;
        }
        InterlockedIncrement(&fallback);"""


def build(prefix, root):
    def edit(file, before, after):
        code = file.read_text(encoding="utf-8")
        assert code.count(before) == 1
        file.write_text(code.replace(before, after), encoding="utf-8")

    shutil.copytree(ROOT / "native", root / "native")
    shutil.copyfile(ROOT / "LICENSE", root / "LICENSE")
    (root / "scripts").mkdir()
    for name in ("ffmpeg.sh", "video_pack.py"):
        shutil.copyfile(ROOT / "scripts" / name, root / "scripts" / name)
    # Force hardware activation even on the first small test clip.
    device = root / "native/video_assist.h"
    edit(device, "p->width*p->height<850000 || ", "")
    edit(device, "++assist.streak==96", "++assist.streak==1")
    pack = root / "native/video_pack.c"
    header = '#include "video_assist.h"'
    edit(pack, header, header + "\n" + COUNTERS)
    edit(pack, "if (gpu_sample(&assist.board.scale,f,edge,out,meta)) return 1;", VERIFY)
    video_pack.ROOT = root
    video_pack.make_pack(prefix, root / "HarepathVideo")


def run(directory, groups):
    dll = ctypes.WinDLL(str(directory / "HarepathVideo/HarepathVideo.dll"), winmode=0x900)
    fun = dll.video_tile_v1
    fun.argtypes = [ctypes.c_wchar_p, ctypes.c_uint, ctypes.c_void_p, ctypes.POINTER(Meta)]
    fun.restype = ctypes.c_int
    close = dll.close_video_v1
    wait = dll.wait_device
    for func in (close, wait):
        func.restype = None
        func.argtypes = []
    exact, wrong, fallback = (ctypes.c_long.in_dll(dll, field) for field in ("exact", "wrong", "fallback"))

    def tile(case):
        path, edge = case
        buf = ctypes.create_string_buffer(4 * edge * edge + 32)
        meta = Meta()
        assert fun(str(path), edge, buf, ctypes.byref(meta)), case
        assert 0 < meta.width <= edge and 0 < meta.height <= edge and not any(buf.raw[-32:])

    sets = [[path] for path, _, angle in cases(directory) if angle == 1]
    sets += [sorted(folder.glob("*.mp4"))[:48] for folder in groups]
    sizes = [38, 95, 96, 129, 192, 257, 368, 384]
    for group in sets:
        assert group
        try:
            tile((group[0], 96))
            wait()
            before = exact.value
            jobs = [(group[i % len(group)], sizes[i % len(sizes)]) for i in range(144)]
            with ThreadPoolExecutor(2) as pool:
                list(pool.map(tile, jobs))
            counts = exact.value - before, wrong.value, fallback.value
            assert counts == (len(jobs), 0, 0), (group[0], counts)
        finally:
            close()
    print(f"{exact.value} GPU thumbnails match full downloads byte for byte")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", type=Path, default=ROOT / "out/video-codec/ffmpeg-install")
    parser.add_argument("--verify", type=Path, help=argparse.SUPPRESS)
    parser.add_argument("groups", nargs="*", type=Path)
    args = parser.parse_args()
    if args.verify:
        run(args.verify, [folder.resolve(strict=True) for folder in args.groups])
    else:
        with tempfile.TemporaryDirectory(prefix="harepath-sampler-") as work:
            build(args.prefix.resolve(strict=True), Path(work))
            # Let Windows release the loaded DLLs before removing the build.
            subprocess.run([sys.executable, __file__, "--verify", work, *args.groups],
                           check=True, timeout=180)
