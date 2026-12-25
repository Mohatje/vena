"""Run Blood's AddressSanitizer tests on Windows with Clang's DLL CRT."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    cc = os.environ.get("BLOOD_CC") or "clang.exe"
    resource = subprocess.check_output([cc, "-print-resource-dir"], text=True).strip()
    lib = Path(resource) / "lib" / "windows"
    runtime = lib / "clang_rt.asan_dynamic-x86_64.dll"
    if not runtime.is_file():
        raise SystemExit(f"Could not find {runtime}")
    out = ROOT / "out"
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out, prefix="asan-") as directory:
        env = dict(os.environ, TEMP=directory, TMP=directory, TMPDIR=directory,
                   BLOOD_NO_VERDICT_CACHE="1", CCC_OVERRIDE_OPTIONS="#+-D_DLL",
                   PATH=str(lib) + os.pathsep + os.environ["PATH"])
        # Blood strips PATH from pure tests. Put the runtime next to each
        # test runner in this invocation's private scratch directory as
        # soon as the compiler creates it, before the link step finishes.
        cmd = ["blood", "--frozen", "test", "--asan", "--timeout", "120"]
        with subprocess.Popen(cmd, cwd=ROOT, env=env) as process:
            staged = set()
            while True:
                for folder in Path(directory).glob(f".k2-*.blood-tmp-{process.pid}-*"):
                    if folder in staged or not folder.name.startswith((".k2-test.", ".k2-cohort.", ".k2-batch.")):
                        continue
                    if folder.is_dir() and folder.resolve().parent == Path(directory):
                        dest = folder / runtime.name
                        if not dest.exists():
                            try:
                                with dest.open("xb") as target, runtime.open("rb") as source:
                                    shutil.copyfileobj(source, target)
                                staged.add(folder)
                            except (FileNotFoundError, FileExistsError):
                                pass
                try:
                    return process.wait(timeout=0.025)
                except subprocess.TimeoutExpired:
                    continue


if __name__ == "__main__":
    raise SystemExit(main())
