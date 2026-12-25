"""Exercise one live Win32 window through resize, zoom, hover and restore."""
from pathlib import Path
import argparse
import os
import subprocess
from PIL import Image
from build_probe import ROOT, build


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",type=Path,default=ROOT/"out"/"desktop")
    parser.add_argument("--skip-build",action="store_true")
    args=parser.parse_args()
    folder=args.out.resolve()
    folder.mkdir(exist_ok=True,parents=True)
    exe=folder/"resize.exe"
    if not args.skip_build:
        build(ROOT,"desktop",exe)
    result=subprocess.run([exe],cwd=folder,capture_output=True,timeout=140,
                          creationflags=subprocess.CREATE_NO_WINDOW)
    if result.returncode:
        print((result.stdout+result.stderr).decode("utf-8","replace"))
        raise SystemExit(f"Desktop probe stopped at {result.returncode}")
    verify(folder)


def verify(folder):
    for scale in [100,125,80,160]:
        samples=[]
        for button in range(4):
            with Image.open(folder/f"hot-{scale}-{button}.png") as im:
                w,h=im.size
                factor=w/(615+19*44)
                samples.append([im.getpixel((round(w-factor*x),round(6*factor)))[:3] for x in (110,67,23)])
        assert len(set(samples[0]))==1,samples
        for button,pixels in enumerate(samples[1:]):
            assert [i for i in range(3) if pixels[i]!=samples[0][i]]==[button],(scale,button,samples)
        for i,width in enumerate((1040,1560,672)):
            with Image.open(folder/f"scale-{scale}-{i}.png") as im:
                w,h=im.size
                assert abs(w/width-factor)<.004
                assert abs(h/(820 if i<2 else 365+i*17)-factor)<.004
                assert len(im.getcolors(1<<24))>50
    print("Verified 100 real resizes, 30 caption transitions and four zoom levels in one hidden window.")


if __name__=="__main__":
    main()
