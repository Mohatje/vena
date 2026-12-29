"""Fresh-process startup and navigation timings for the generated fixtures."""
from pathlib import Path
import argparse, csv, math, os, re, statistics, subprocess, time
try:
    import psutil
except ImportError:
    psutil = None

ROOT = Path(__file__).resolve().parents[1]
def trial(exe, mode, amount, software=False):
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    folder = ROOT / ".local" / "fixtures" / str(amount)
    if psutil is not None:
        psutil.cpu_percent()
    start = time.perf_counter_ns()
    run = subprocess.run([exe, *(["--software"] if software else []), mode, folder], cwd=ROOT, capture_output=True, timeout=40, creationflags=flags)
    elapsed = (time.perf_counter_ns() - start) // 1000
    data = (run.stdout + run.stderr).decode("utf-8", "replace")
    if run.returncode:
        raise RuntimeError(f"Harepath exited with {run.returncode}\n{data}")
    values = {k: int(v) for k,v in re.findall(r'([a-z0-9_]+)=(\d+)', data)}
    if psutil is not None:
        values["system_cpu_pct"] = psutil.cpu_percent()
    if values["files"] != amount or values["matches"] != amount//8:
        raise AssertionError(data)
    if mode.startswith("--bench-") and (not 0 < values["first_count"] <= amount or values["readbacks"] < 7):
        raise AssertionError(data)
    return dict(case=mode[2:], entries=amount, wall_us=elapsed, **values)

def run_all(exe, repeats, target):
    rows = []
    for mode,amount in [("--bench-ui",1000),("--bench-navigation",100000),("--bench",100000)]:
        current = [trial(exe, mode, amount) for _ in range(repeats+1)]
        for i,row in enumerate(current):
            row["run"] = i
        print(mode,amount,flush=True)
        if psutil is not None:
            load = [row["system_cpu_pct"] for row in current[1:]]
            print(f"  System CPU median {statistics.median(load):.1f}%, range {min(load):.1f}–{max(load):.1f}%", flush=True)
        for key in current[0]:
            if not key.endswith("_us"):
                continue
            times = sorted(row[key]/1000 for row in current[1:])
            p95 = times[math.ceil(0.95 * len(times))-1]
            print(f"  {key[:-3]:20s} first={current[0][key]/1000:8.2f}  median={statistics.median(times):8.2f}  p95={p95:8.2f} ms",flush=True)
        rows.extend(current)
    with target.open("w", newline="", encoding="utf-8") as f:
        writer=csv.DictWriter(f, fieldnames=list(dict.fromkeys(k for row in rows for k in row)))
        writer.writeheader()
        writer.writerows(rows)

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("binary",type=Path)
    p.add_argument("--trials",type=int,default=30)
    p.add_argument("--csv",type=Path,default=ROOT/"out"/"timings.csv")
    args=p.parse_args()
    run_all(args.binary.resolve(),args.trials,args.csv)
