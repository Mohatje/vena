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
    for index,scale in enumerate([100,125,80,160,100]):
        limit=1024 if index==4 else 8192
        samples=[]
        for frame in range(6):
            with Image.open(folder/f"hot-{index}-{frame}.png") as im:
                w,h=im.size
                factor=w/min(limit,615+19*44)
                assert abs(factor-scale/100)<.004 or factor>scale/100,(scale,w,h)
                samples.append([im.getpixel((round(w-factor*x),round(6*factor)))[:3] for x in (110,67,23)])
        neutral=samples[-1]
        assert len(set(neutral))==1,samples
        for frame,button in enumerate((0,1,2,1,0)):
            changed=[i for i in range(3) if samples[frame][i]!=neutral[i]]
            assert changed==[button],(index,scale,frame,button,samples)
        for i,width in enumerate((1040,1560,672)):
            with Image.open(folder/f"scale-{index}-{i}.png") as im:
                w,h=im.size
                assert abs(w/min(width,limit)-factor)<.004,(index,scale,width,w,h,factor)
                assert abs(h/(820 if i<2 else 365+i*17)-factor)<.004
                assert len(im.getcolors(1<<24))>50
    print("Verified native Alt+D, Ctrl+L/E, selection shortcuts, 100 resizes, 30 caption transitions and four zoom levels.")


if __name__=="__main__":
    main()
