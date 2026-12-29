"""Exercise release benchmarks on native runners with small, disposable inputs."""
import os
from pathlib import Path
import re
from statistics import median
import sys
import tempfile

from smoke import ROOT, run


def trial(exe, mode, path, *, fixed=True):
    flags = ["--fixed-viewport"] if fixed and mode=="--bench-library" else []
    raw = run(exe, mode, *flags, path, threads=8)
    values = {k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",raw)}
    if mode == "--bench-library":
        assert values["entries"] == values["covered"] == values["last"] == 256, raw
        w, h = values["view_width"], values["view_height"]
        if fixed:
            assert (w,h) == (1200,750), raw
        space = w - (156 if w>=718 else 0) - 2
        preview = max(242,min(420,w/4))+1 if space>=760 else 0
        capacity = max(1,int((space-preview-14)//120)) * max(1,(h-107)//80)
        assert values["slots_visible"] == capacity, raw
        assert values["visible"] == values["shown"] == min(capacity,256), raw
        if fixed:
            assert values["shown"] == 48, raw
        assert values["decoded"] >= 256 and values["shown_cells"] >= 256, raw
        assert values["missing_cells"] == values["failed"] == values["fallback"] == 0, raw
    else:
        assert values["files"] == 4096 and values["matches"] == 512, raw
        if mode == "--bench-navigation":
            assert values["readbacks"] >= 7 and 0 < values["first_count"] <= 4096, raw
    return values


def summarize(exe):
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="ci-workload-",dir=ROOT/"out") as tmp:
        folder = Path(tmp)/"Files"
        media = Path(tmp)/"Pictures"
        folder.mkdir()
        media.mkdir()
        for i in range(4096):
            prefix = "test" if i%8 == 0 else "sample"
            (folder/f"{prefix}-{i}.txt").touch()
        for i in range(256):
            rgb = bytes([i, (7*i)%256, 255-i])
            (media/f"sample {i:04}.ppm").write_bytes(b"P6\n128 96\n255\n"+rgb*128*96)
        rows = ["### Harepath benchmark smoke test",
                "Medians of three runs on this runner. Times are informational.",
                "", "| Workload | Median |", "|:--|--:|"]
        for mode, directory, metrics in [
            ("--bench",folder,{"scan_sort_us":"Read and sort 4,096 entries","filter_us":"Filter to 512 matches"}),
            ("--bench-navigation",folder,{"first_us":"First rendered rows","full_us":"Complete rendered listing"}),
            ("--bench-library",media,{"viewport_us":"First 48 PPM thumbnails","elapsed_us":"Visit all 256 thumbnails"}),
        ]:
            samples = [trial(exe, mode, directory) for _ in range(3)]
            for key, label in metrics.items():
                rows.append(f"| {label} | {median(s[key] for s in samples)/1000:.2f} ms |")
        if sys.platform=="win32":
            desktop = trial(exe,"--bench-library",media,fixed=False)
            rows.extend(["", f"Also covered 256 images in a real hidden {desktop['view_width']} × "
                f"{desktop['view_height']} window with {desktop['shown']} thumbnails on the first page."])
        message = "\n".join(rows)+"\n"
        print(message,flush=True)
        if os.environ.get("GITHUB_STEP_SUMMARY"):
            with Path(os.environ["GITHUB_STEP_SUMMARY"]).open("a",encoding="utf-8") as file:
                file.write(message)


if __name__=="__main__":
    summarize(Path(sys.argv[1]).resolve())
