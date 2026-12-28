"""Time externally written files until the corresponding list survives a GPU readback.

Only paired.py supplies the temporary fixture. Each operation starts after the
previous result is visible. The same trial uses the same delays for both builds.
"""
from contextlib import contextmanager
import os
from pathlib import Path
import random
from statistics import median
import subprocess
import tempfile
from threading import Timer
import time

COUNTS = {"changes1": 1000, "changes50": 50000}
ACTIONS = ("create", "write", "replace", "rename", "add_64", "remove_64", "delete")


@contextmanager
def directory(case):
    root = Path(__file__).resolve().parents[1]/"out"
    root.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=root, prefix="observed-") as name:
        path = Path(name)
        (path/"a-anchor.txt").write_text("Harepath", encoding="ascii")
        for i in range(COUNTS[case]-1):
            (path/f"z-{i}.txt").touch()
        yield path


def observe(exe, folder, count, trial):
    target, renamed = folder/"b-new.txt", folder/"c-renamed.txt"
    temporary = folder/"y-tmp"
    batch = [folder/f"d-file-{i:02}" for i in range(64)]
    generator = random.Random(9267 + trial)
    data = b"desk"*1024
    env = dict(os.environ, BLOOD_THREADS="16")
    env.pop("BLOOD_UI_FORCE_WARP", None)
    env.pop("HAREPATH_TEST", None)
    with subprocess.Popen([exe,"--bench-idle",folder], env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0)) as child:
        deadline = Timer(55, child.kill)
        deadline.start()
        elapsed, writer, recent = [], [], []
        start = initial = latest = 0
        expected = 0
        try:
            for raw in child.stdout:
                end = time.perf_counter_ns()
                line = raw.decode("utf-8","replace").strip()
                recent = recent[-5:] + [line]
                if not line.startswith("observed,"):
                    continue
                i, n, frames, redraws = map(int,line.split(",")[1:])
                extra = 65 if i%7 == 5 else int(i%7 != 0)
                if i != expected or n != count+extra or frames != i+3 or (i and redraws <= latest):
                    raise ValueError(f"Incorrect observation {expected}: {line}")
                if i:
                    elapsed.append((end-start)//1000)
                else:
                    initial = redraws
                latest = redraws
                if i == 28:
                    break
                expected += 1
                # Vary the phase relative to the old periodic poll. No delay
                # is included in the edit or observation timers.
                action = ACTIONS[i%7]
                time.sleep(generator.randrange(240,830)/1000)
                start = time.perf_counter_ns()
                if action == "create":
                    target.open("xb").close()
                elif action == "write":
                    with target.open("r+b") as output:
                        output.write(data)
                elif action == "replace":
                    with temporary.open("xb") as output:
                        output.write(data*2)
                    temporary.replace(target)
                elif action == "rename":
                    target.rename(renamed)
                elif action == "add_64":
                    for file in batch:
                        file.open("xb").close()
                elif action == "remove_64":
                    for file in batch:
                        file.unlink()
                else:
                    renamed.unlink()
                writer.append((time.perf_counter_ns()-start)//1000)
            if child.wait() or len(elapsed) != 28 or len(writer) != 28:
                raise RuntimeError("Missing external edits\n"+"\n".join(recent))
        finally:
            deadline.cancel()
            if child.poll() is None:
                child.kill()
                child.wait()
    if any(f.exists() for f in [target,renamed,temporary,*batch]):
        raise RuntimeError("Test files still present after the final deletion")
    values = dict(entries=count, edits=len(elapsed), redraws=latest-initial, writer_us=median(writer),
                  edit_us=median(elapsed), edit_p95_us=sorted(elapsed)[26], worst_us=max(elapsed))
    for j, action in enumerate(ACTIONS):
        values[action+"_us"] = median(elapsed[j::7])
        values[action+"_io_us"] = median(writer[j::7])
    return values,elapsed
