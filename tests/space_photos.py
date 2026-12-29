"""Fetch the optional 55-photo benchmark. No images are bundled with Harepath."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import re
from urllib.request import urlopen


HERE=Path(__file__).resolve().parent
DEST=HERE.parent/".local"/"fixtures"/"space-55"/"Library"


def fetch(item):
    name,url,size=item["name"],item["source"],item["size"]
    if not re.fullmatch(r"[a-zA-Z0-9 _-]+\.jpg",name) or not 1<=size<=24*1024*1024:
        raise ValueError(name)
    if not re.fullmatch(r"https://images-assets\.nasa\.gov/image/[-\w%]+/[-\w%]+~(?:orig|large|medium)\.jpg",url):
        raise ValueError(url)
    target=DEST/name
    if target.is_symlink() or target.resolve()!=target:
        raise ValueError(name)
    if target.exists():
        if target.stat().st_size==size and sha256(target.read_bytes()).hexdigest()==item["sha"]:
            return
        raise FileExistsError(name)
    with urlopen(url,timeout=45) as src:
        data=src.read(size+1)
    if len(data)!=size or sha256(data).hexdigest()!=item["sha"]:
        raise ValueError(f"Data changed for {name}")
    with target.open("xb") as file:
        file.write(data)


if __name__=="__main__":
    manifest=json.loads((HERE/"space_photos.json").read_text(encoding="utf-8"))
    if DEST.resolve()!=DEST:
        raise SystemExit("Unexpected fixture path")
    DEST.mkdir(parents=True,exist_ok=True)
    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(fetch,manifest))
    assert {p.name for p in DEST.iterdir()}=={item["name"] for item in manifest}
    print(f"Verified {len(manifest)} NASA Image and Video Library files")
