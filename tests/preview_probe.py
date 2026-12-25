"""Time the actual single-item inspector without charging directory enumeration."""
import argparse
import sys
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def build(checkout, source, compare=False):
    checkout.mkdir(parents=True, exist_ok=False)
    for name in ("package.blood", "package.lock"):
        shutil.copyfile(source/name, checkout/name)
    for name in ("src", "native"):
        shutil.copytree(source/name, checkout/name)
    main = checkout/"src/main.blood"
    content = main.read_text(encoding="utf-8")
    assert content.count("pub fn main() -> u8 {") == 1
    main.write_text(content.split("pub fn main() -> u8 {")[0], encoding="utf-8")
    probe="decoder_probe.blood" if compare else "preview_probe.blood"
    shutil.copyfile(ROOT/"tests"/probe, checkout/"src"/probe)
    for args in (["pkg", "fetch"], ["--all-errors", "check"],
                 ["--frozen", "build", "--release", "-o", "probe.exe"]):
        subprocess.run(["blood", *args], cwd=checkout, check=True)


def run(exe, folder, count, passes, out):
    r = subprocess.run([exe, folder.resolve(), str(count), str(passes)], check=True,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=600)
    lines = r.stderr.decode("utf-8").splitlines()
    assert len(lines) == 1+count*passes, lines[:3]
    assert lines[0].startswith("pass,index,")
    out.write_text("\n".join(lines)+"\n", encoding="utf-8")
    print("Wrote", out, len(lines)-1, "measurements")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("--source", type=Path, default=ROOT)
    parser.add_argument("--count", type=int, default=100)
    parser.add_argument("--passes", type=int, default=3)
    parser.add_argument("--csv", type=Path, required=True)
    parser.add_argument("--compare-codecs",action="store_true",help="compare scaled JPEG decoders on Windows")
    args = parser.parse_args()
    if args.compare_codecs and sys.platform != "win32":
        parser.error("The WIC comparison requires Windows.")
    args.csv.parent.mkdir(parents=True,exist_ok=True)
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="decode-", dir=ROOT/"out") as tmp:
        base = Path(tmp)/"source"
        build(base, args.source,args.compare_codecs)
        if args.compare_codecs:
            trial=subprocess.run([base/"probe.exe",args.folder.resolve(),str(args.count)],
                                 capture_output=True,check=True,timeout=600)
            assert trial.stderr.startswith(b"index,bytes,box,codec,")
            args.csv.write_bytes(trial.stderr)
        else:
            run(base/"probe.exe", args.folder, args.count, args.passes, args.csv)
