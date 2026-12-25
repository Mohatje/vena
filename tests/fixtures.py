"""Generate repeatable, strictly local explorer workloads. No user paths accepted."""
import argparse
from pathlib import Path
import random

BASE = Path(__file__).resolve().parents[1]
SANDBOX = BASE / ".local" / "fixtures"

def workspace():
    if not SANDBOX.resolve().is_relative_to(BASE):
        raise SystemExit("fixture directory must stay in the workspace")
    SANDBOX.mkdir(parents=True, exist_ok=True)
    return SANDBOX

def populate(count):
    folder = workspace() / str(count)
    if not folder.resolve().is_relative_to(SANDBOX):
        raise SystemExit("unexpected path")
    folder.mkdir(exist_ok=True)
    indices = list(range(count))
    random.Random(37).shuffle(indices)
    for i in indices:
        prefix = "test" if i % 8 == 0 else "sample"
        ext = ("png", "txt", "ts", "json", "md", "log")[i % 6]
        path = folder / f"{prefix}-{i}.{ext}"
        try:
            path.open("xb").close()
        except FileExistsError:
            pass
    print(folder, flush=True)

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--large", action="store_true")
    args = parser.parse_args()
    populate(1000)
    if args.large:
        populate(100000)
