"""Create, validate and discard exactly one file-operation benchmark fixture."""
from hashlib import file_digest
from pathlib import Path
import random
import re
import tempfile

OUT = Path(__file__).resolve().parents[1] / "out"


def digest(path):
    with path.open("rb") as stream:
        return file_digest(stream, "sha256").digest()


def exercise(exe, run):
    OUT.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="harepath-operations-",dir=OUT) as work:
        root=Path(work)
        for folder in ["Existing","Flat","Copy","Small","Tree/child","Tree/child/deeper","Tree/empty"]:
            (root/folder).mkdir(parents=True)
        (root/".fixture").touch()
        text=("Harepath text preview · År 2026\n"*1200).encode("utf-8")
        (root/"Text.md").write_bytes(text)
        for i in range(1,1001):
            name="Text.md" if i==1 else f"Text ({i}).md"
            (root/"Existing"/name).write_text(str(i),encoding="ascii")
        files={}
        for i in range(96):
            block=random.Random(i).randbytes(4096)
            name=f"document {i:03}.txt"
            files[name]=block
            (root/"Small"/name).write_bytes(block)
            (root/("Tree","Tree/child","Tree/child/deeper")[i%3]/name).write_bytes(block)
        with (root/"Large.bin").open("xb") as dest:
            rng=random.Random(193)
            for _ in range(32):
                dest.write(rng.randbytes(1024*1024))
        large=digest(root/"Large.bin")
        data,_=run(exe,[root])
        results={k+"_ns":int(v) for k,v in re.findall(r"^(\w+),(\d+),\d+\r?$",data,re.M)}
        assert len(results)==13,data
        assert (root/"notes.txt").read_bytes()==b""
        assert not (root/"notes-final.txt").exists()
        assert not any((root/"Moved").iterdir())
        for folder in ["Small","Flat"]:
            assert {f.name:f.read_bytes() for f in (root/folder).iterdir()}==files
        for tree in [root/"Tree",root/"Copy/Tree"]:
            assert (tree/"empty").is_dir() and not any((tree/"empty").iterdir())
            assert sum(1 for f in tree.rglob("*") if f.is_file())==96
            for i,(name,block) in enumerate(files.items()):
                assert (tree/(".","child","child/deeper")[i%3]/name).read_bytes()==block
        assert digest(root/"Large.bin")==digest(root/"Copy/Large.bin")==large
        assert (root/"Text.md").read_bytes()==(root/"Existing/Text (1001).md").read_bytes()==text
        for i in range(1,1001):
            name="Text.md" if i==1 else f"Text ({i}).md"
            assert (root/"Existing"/name).read_text(encoding="ascii")==str(i)
        return results
