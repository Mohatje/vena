"""Build the verified Blood release as a local workspace on Linux.

Blood 0.0.22 blocks assembly in external C packages. Its own Linux UI host uses
ELF .deplibs assembly to name the desktop libraries. Build these exact sources
as workspace members, as in Anomaly's tree, without changing the package cache.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from blood_workspace import ROOT, stage

DIST = ROOT / "dist"


def main():
    prefix = Path(os.environ["WGPU_PREFIX"]).resolve() if os.environ.get("WGPU_PREFIX") else None
    env = os.environ.copy()
    testing = env.get("HAREPATH_TEST") == "1"
    if prefix and not shutil.which("patchelf"):
        raise SystemExit("Install patchelf to build a bundle with WGPU_PREFIX")
    DIST.mkdir(exist_ok=True)
    (ROOT / "out").mkdir(exist_ok=True)
    # The outer build runs a frozen fetch before staging local members.
    with tempfile.TemporaryDirectory(dir=ROOT / "out", prefix="blood-linux-") as tmp:
        root = Path(tmp)
        stage(root, prefix)
        runtime = root / "pkg/ui/wgpu-lib/libwgpu_native.so"
        if prefix and testing:
            # Pure Blood test processes have no LD_LIBRARY_PATH. Give only
            # this private test copy a self-contained, absolute library name.
            subprocess.run(["patchelf", "--set-soname", runtime, runtime], check=True)

        def blood(*args):
            print("blood", *args, flush=True)
            subprocess.run(["blood", *args], cwd=root, env=env, check=True)

        blood("pkg", "lock")
        blood("--all-errors", "check")
        if testing:
            env["BLOOD_NO_VERDICT_CACHE"] = "1"
            blood("--frozen", "test", "harepath", "--release", "--timeout", "180")
        blood("--frozen", "build", "harepath.main", "--release", "-o", "harepath-bin")
        binary = root / "harepath-bin"
        if prefix:
            if testing:
                subprocess.run(["patchelf", "--replace-needed", runtime, runtime.name, binary], check=True)
            subprocess.run(["patchelf", "--set-rpath", "$ORIGIN/lib", binary], check=True)
            linked = subprocess.check_output(["patchelf", "--print-needed", binary], text=True).splitlines()
            if runtime.name not in linked or str(runtime) in linked:
                raise SystemExit("Could not verify the portable wgpu-native dependency")
            (DIST / "lib").mkdir(exist_ok=True)
            shutil.copy2(prefix / "lib/libwgpu_native.so", DIST / "lib")
        binary.replace(DIST / "harepath")


if __name__ == "__main__":
    main()
