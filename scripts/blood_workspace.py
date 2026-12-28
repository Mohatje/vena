"""Stage Harepath and the frozen Blood 0.0.22 packages as local members."""
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil

ROOT = Path(__file__).resolve().parents[1]
# Local FFI members are trusted. Revisit this workaround before upgrading Blood.
LOCK = "8ed9ce4d2dedcbc2b253441f19e39ee3e9444c5fa0ea9a4a05e6e46694414e03"


def stage(root, prefix=None, source_root=ROOT):
    spec = (source_root / "package.lock").read_text(encoding="utf-8")
    if sha256(spec.encode()).hexdigest() != LOCK:
        raise SystemExit("Unexpected package.lock for the Blood 0.0.22 workspace")
    members = ["harepath"]
    for entry in spec.split("LockedDep {")[1:]:
        rel = re.search(r'path: "([^"]+)"', entry)[1]
        digest = re.search(r'hash: "blake3:([0-9a-f]{64})"', entry)[1]
        source = source_root / ".blood" / "pkgs" / digest
        target = root / rel
        members.append(rel)
        # Only Harepath's tests are in scope. Upstream's test-only verify package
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
        shutil.copytree(source_root / folder, root / "harepath" / folder)
    # Workspace members resolve by name. Callback grants apply to external
    # packages only. Keep the explicit allow_ffi on Harepath's UI dependency.
    app = (source_root / "package.blood").read_text(encoding="utf-8")
    app = app.replace(", source: .Blood", "")
    app = app.replace(', allow_callbacks: ["blood_ui_live_relayout_cb"]', "")
    app = app.replace('    toolchain: "0.0.22"\n', "")
    (root / "harepath/package.blood").write_text(app, encoding="utf-8")
    workspace = 'Workspace { toolchain: "0.0.22", members: ' + json.dumps(members) + ' }\n'
    (root / "workspace.blood").write_text(workspace, encoding="utf-8")
