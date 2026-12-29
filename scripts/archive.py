"""Package only project-owned files and the explicitly selected runtime."""
import argparse
from hashlib import sha256
from pathlib import Path
import tarfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"
VERSION = (ROOT/"VERSION").read_text(encoding="ascii").strip()
PREFIX = "Harepath-" + VERSION


def collect(folder):
    for path in sorted((ROOT/folder).rglob("*")):
        if path.is_file() and not path.is_symlink() and "__pycache__" not in path.parts and path.suffix not in {".pyc",".pdb"}:
            yield path.relative_to(ROOT).as_posix(), path


def contents(*, source_tree=False):
    # The illustrated README belongs to the source. Keep app packages small
    # and usable offline with a short introduction and the local guides.
    yield "README.md", ROOT/("README.md" if source_tree else "scripts/welcome.md")
    yield "VERSION", ROOT/"VERSION"
    yield "LICENSE", ROOT/"LICENSE"
    yield from collect("docs")
    yield from collect("notices")


def write_zip(path, names):
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as bundle:
        for name, local in names:
            bundle.write(local,name)
    with zipfile.ZipFile(path) as bundle:
        assert bundle.testzip() is None
        assert len(set(bundle.namelist())) == len(bundle.namelist())
    return path


def source():
    files = list(contents(source_tree=True))
    for name in (".gitignore",".gitattributes","RELEASE.md","package.blood","package.lock","DESIGN.md","explorer-concept.html"):
        files.append((name, ROOT/name))
    for folder in ("src","native","scripts","tests",".github/workflows","assets"):
        files.extend(collect(folder))
    return write_zip(DIST/(PREFIX+"-source.zip"),files)


def windows(exe):
    return write_zip(DIST/(PREFIX+"-windows-x64.zip"),[("Harepath.exe",exe), *contents()])


def linux(exe, runtime):
    files = [("harepath",exe), ("lib/libwgpu_native.so",runtime), *contents()]
    path = DIST/(PREFIX+"-linux-x64.tar.gz")
    with tarfile.open(path,"w:gz") as archive:
        for name, local in files:
            meta = archive.gettarinfo(str(local),"Harepath/"+name)
            meta.uid = meta.gid = 0
            meta.uname = meta.gname = "root"
            meta.mode = 0o755 if name=="harepath" else 0o644
            with local.open("rb") as stream:
                archive.addfile(meta,stream)
    with tarfile.open(path) as archive:
        for name, local in files:
            assert archive.extractfile("Harepath/"+name).read()==local.read_bytes()
        assert archive.getmember("Harepath/harepath").mode==0o755
    return path


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--windows", type=Path, help="resource-stamped Harepath.exe")
    parser.add_argument("--linux", type=Path, nargs=2, metavar=("HAREPATH","LIBWGPU"))
    args=parser.parse_args()
    DIST.mkdir(exist_ok=True)
    made=[source()]
    if args.windows:
        made.extend((windows(args.windows),args.windows))
    if args.linux:
        made.append(linux(*args.linux))
    lines=[]
    for file in made:
        digest=sha256(file.read_bytes()).hexdigest()
        lines.append(f"{digest}  {file.name}\n")
        print(f"{file.name}  {file.stat().st_size:,} bytes")
    (DIST/"SHA256SUMS.txt").write_text("".join(lines),encoding="ascii")
