"""Build the verified Blood release as a local workspace on Linux.

Blood 0.0.22 blocks assembly in external C packages. Its own Linux UI host uses
ELF .deplibs assembly to name the desktop libraries. Build these exact sources
as workspace members, as in Anomaly's tree, without changing the package cache.
"""
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"
# Local FFI members are trusted. Revisit this workaround before upgrading Blood.
LOCK = "8ed9ce4d2dedcbc2b253441f19e39ee3e9444c5fa0ea9a4a05e6e46694414e03"


def stage(root, prefix):
    spec = (ROOT / "package.lock").read_text(encoding="utf-8")
    if sha256(spec.encode()).hexdigest() != LOCK:
        raise SystemExit("Unexpected package.lock for the Blood 0.0.22 Linux build")
    members = ["vena"]
    for entry in spec.split("LockedDep {")[1:]:
        rel = re.search(r'path: "([^"]+)"', entry)[1]
        digest = re.search(r'hash: "blake3:([0-9a-f]{64})"', entry)[1]
        source = ROOT / ".blood" / "pkgs" / digest
        target = root / rel
        members.append(rel)
        # Only Vena's tests are in scope. Upstream's test-only verify package
        # and thousands of upstream tests are absent from our dependency graph.
        shutil.copytree(source, target, dirs_exist_ok=True, ignore=shutil.ignore_patterns("*tests.blood"))
        # Frozen dependencies are read-only for a normal Unix user. Only
        # change permissions on the disposable copy owned by this build.
        target.chmod(0o755)
        for path in target.rglob("*"):
            if path.is_dir():
                path.chmod(0o755)
        manifest = target / "package.blood"
        manifest.chmod(0o644)
        text = manifest.read_text(encoding="utf-8")
        text = text.replace('test_deps: [Dep { name: "verify" }]', "")
        text = re.sub(r', exclude: \["[^\n]+?"\]', "", text)
        text = re.sub(r' +Batch \{ name: "tests".*?\n', "", text)
        if rel == "pkg/ui" and prefix:
            shutil.copytree(prefix / "include/webgpu", target / "linux/webgpu")
            (target / "wgpu-lib").mkdir()
            shutil.copy2(prefix / "lib/libwgpu_native.so", target / "wgpu-lib")
            text = text.replace('ld_flags: ["-L/usr/local/lib", "-Wl,-rpath,/usr/local/lib"]',
                                'lib_dirs: ["wgpu-lib"]')
        manifest.write_text(text, encoding="utf-8")

    for folder in ("src", "native"):
        shutil.copytree(ROOT / folder, root / "vena" / folder)
    # Workspace members resolve by name. Callback grants apply to external
    # packages only. Keep the explicit allow_ffi on Vena's UI dependency.
    app = (ROOT / "package.blood").read_text(encoding="utf-8")
    app = app.replace(", source: .Blood", "")
    app = app.replace(', allow_callbacks: ["blood_ui_live_relayout_cb"]', "")
    app = app.replace('    toolchain: "0.0.22"\n', "")
    (root / "vena/package.blood").write_text(app, encoding="utf-8")
    workspace = 'Workspace { toolchain: "0.0.22", members: ' + json.dumps(members) + ' }\n'
    (root / "workspace.blood").write_text(workspace, encoding="utf-8")


def main():
    prefix = Path(os.environ["WGPU_PREFIX"]).resolve() if os.environ.get("WGPU_PREFIX") else None
    env = os.environ.copy()
    testing = env.get("VENA_TEST") == "1"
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
            blood("--frozen", "test", "vena", "--release", "--timeout", "180")
        blood("--frozen", "build", "vena.main", "--release", "-o", "vena-bin")
        binary = root / "vena-bin"
        if prefix:
            if testing:
                subprocess.run(["patchelf", "--replace-needed", runtime, runtime.name, binary], check=True)
            subprocess.run(["patchelf", "--set-rpath", "$ORIGIN/lib", binary], check=True)
            linked = subprocess.check_output(["patchelf", "--print-needed", binary], text=True).splitlines()
            if runtime.name not in linked or str(runtime) in linked:
                raise SystemExit("Could not verify the portable wgpu-native dependency")
            (DIST / "lib").mkdir(exist_ok=True)
            shutil.copy2(prefix / "lib/libwgpu_native.so", DIST / "lib")
        binary.replace(DIST / "vena")


if __name__ == "__main__":
    main()
