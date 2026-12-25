"""Link a diagnostic entry point into an isolated copy of Vena's sources."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def build(source, probe, output, interval_ms=16, rounds=128):
    output = output.resolve()
    output.parent.mkdir(exist_ok=True, parents=True)
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="probe-", dir=ROOT/"out") as tmp:
        folder = Path(tmp)
        if source.is_file():
            with zipfile.ZipFile(source) as bundle:
                for name in bundle.namelist():
                    if name in ("package.blood", "package.lock") or name.startswith(("src/", "native/")):
                        if not (folder/name).resolve().is_relative_to(folder):
                            raise ValueError(f"Bad member {name}")
                        bundle.extract(name, folder)
        else:
            for name in ("package.blood", "package.lock"):
                shutil.copyfile(source/name, folder/name)
            for name in ("src", "native"):
                shutil.copytree(source/name, folder/name)
        path = folder/"src/main.blood"
        content = path.read_text(encoding="utf-8")
        assert content.count("pub fn main() -> u8 {") == 1
        if probe in ("interactive", "session", "edits", "find"):
            timing = folder/"src/timing.blood"
            code = timing.read_text(encoding="utf-8")
            code = code.replace("if s.active().path!=s.launch {return 0}",
                                "if stats.full_us==0 && s.active().path!=s.launch {return 0}")
            boundary = "    if stats.idle {"
            assert code.count(boundary)==1
            handler = "action_frame"
            if probe in ("session", "find"):
                handler = probe+"_frame"
                shutil.copyfile(ROOT/"tests/interactive_probe.blood", folder/"src/interactive.blood")
            call = handler+"(mut stats,mut s,sh,mut scene)"
            if probe == "edits":
                call = "observe_frame(mut stats,mut s,sh)"
            timing.write_text(code.split(boundary)[0] + "    "+call+"\n}\n", encoding="utf-8")
        elif probe == "showcase":
            # The release executable has no demo actions. The probe steps the
            # same event loop in a private checkout and records settled frames.
            content = content.replace("prepare_scene(mut s,o.scene)", "prepare_showcase(mut s,o.scene)")
            begin = content.index("                if !sh.screenshot(o.shot)")
            end = content.index("            if std.perf.now_ns() - start", begin)
            capture = """                if !s.transfer.active || s.mode is .Conflict {
                    if !sh.screenshot("${o.shot}-$frame_index.png") {return 4}
                    if !showcase_step(mut s,sh,mut scene,o.scene,frame_index) {return 0}
                    frame_index+=1
                    scene.invalidate()
                    continue
                }
            }
"""
            path.write_text(content[:begin] + capture + content[end:], encoding="utf-8")
        elif probe == "fill":
            from pace import instrument_fill
            instrument_fill(path)
        elif probe == "motion":
            from pace import instrument
            instrument(path, interval_ms)
        else:
            path.write_text(content.split("pub fn main() -> u8 {")[0], encoding="utf-8")
        if probe not in ("motion","fill"):
            shutil.copyfile(ROOT/"tests"/(probe+"_probe.blood"), folder/"src/bench_probe.blood")
        if probe == "desktop":
            host = folder/"native/desktop_win.c"
            with host.open("a",encoding="utf-8") as file:
                file.write("\n"+(ROOT/"tests/resize_win.c").read_text(encoding="utf-8"))
        if probe == "session":
            if not 1 <= rounds <= 1024:
                raise ValueError("Invalid session round count")
            entry = folder/"src/bench_probe.blood"
            code = entry.read_text(encoding="utf-8")
            if not (folder/"src/display.blood").is_file():
                code = code.replace("s.active().grid()", "s.active().grid")  # 0.1.1 field
                code = code.replace("s.views.clear()", "")  # no per-folder preferences in 0.1.1
            marker = "const SESSION_ROUNDS:u64 = 128"
            assert code.count(marker) == 1
            entry.write_text(code.replace(marker, f"const SESSION_ROUNDS:u64 = {rounds}"), encoding="utf-8")
        if probe == "operations" and not (folder/"src/copy_batch.blood").exists():
            entry = folder/"src/bench_probe.blood"
            entry.write_text(entry.read_text(encoding="utf-8").replace("execute_batch(","execute("),encoding="utf-8")
        exe = folder/("probe.exe" if sys.platform=="win32" else "probe")
        for args in (["pkg","fetch"], ["--all-errors","check"], ["--frozen","build","--release","-o",exe.name]):
            subprocess.run(["blood",*args], cwd=folder, check=True)
        shutil.copy2(exe, output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", choices=["explorer","listing","interactive","session","edits","preview","decoder","operations","motion","fill","names","find","desktop","showcase"])
    parser.add_argument("output", type=Path)
    parser.add_argument("--source", type=Path, default=ROOT)
    parser.add_argument("--interval-ms",type=int,choices=range(0,51),default=16)
    args = parser.parse_args()
    build(args.source, args.probe, args.output, args.interval_ms)
