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

def populate_tree():
    root = workspace() / "project-tree"
    if root.resolve() != root:
        raise SystemExit("fixture tree must stay in the workspace")
    root.mkdir(exist_ok=True)
    for project in range(16):
        for part in range(16):
            folder = root / f"Project {project}" / f"Day {part:02}"
            if folder.resolve() != folder:
                raise SystemExit("unexpected path in fixture tree")
            folder.mkdir(parents=True,exist_ok=True)
            for i in range(128):
                prefix = "Phase" if i % 8 == 0 else "sample"
                ext = ("PNG", "jpg", "md")[i % 3]
                path = folder / f"{prefix}-{i}-caf\u00e9.{ext}"
                try:
                    path.open("xb").close()
                except FileExistsError:
                    pass
    print(root,flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--large", action="store_true")
    parser.add_argument("--tree",action="store_true",help="also create 32,768 files across 273 directories")
    args = parser.parse_args()
    if args.tree:
        populate_tree()
    populate(1000)
    if args.large:
        populate(100000)
