"""Read actual Windows app/shortcut icon pixels in Harepath's native renderer."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from PIL import Image
from smoke import ROOT, run, verify_png

sys.path.insert(0,str(ROOT/"scripts"))
from windows import icon_file


def fixtures(folder,exe):
    folder.mkdir()
    target=folder/"01 AppLauncher.exe"
    shutil.copyfile(exe,target)
    shortcut=folder/"02 Play game.lnk"
    subprocess.run(["powershell.exe","-NoProfile","-NonInteractive","-Command",
        "$ErrorActionPreference='Stop'; $s=New-Object -ComObject WScript.Shell; "
        "$l=$s.CreateShortcut($env:HAREPATH_LINK); $l.TargetPath=$env:HAREPATH_TARGET; $l.Save()"],
        env=dict(os.environ,HAREPATH_LINK=str(shortcut),HAREPATH_TARGET=str(target)),
        check=True,timeout=30,creationflags=subprocess.CREATE_NO_WINDOW)
    assert shortcut.stat().st_size>0
    (folder/"03 Harepath.ico").write_bytes(icon_file())
    for name in ("04 unins000.dat","05 Invalid.exe","06 Broken.lnk","07 Setup.msi","08 Project.zip",
                 "09 Git.ps1","10 Sales.csv","11 Options.cfg","12 Data.db","13 Report.pdf","14 Readme.md",
                 "15 App.dll","16 Font.ttf","17 Image.iso","18 Code.blood","19 URL.url","20 Film.webm",
                 "21 Music.mp3","22 Photo.jpg","23 Settings.ini","24 Plugin.dylib"):
        (folder/name).write_bytes(b"fixture")


def colors(im,x,y,radius):
    red=blue=0
    for j in range(y-radius,y+radius):
        for i in range(x-radius,x+radius):
            r,g,b=im.getpixel((i,j))[:3]
            red+=r>148 and r>g+70 and r>b+70
            blue+=b>130 and b>r+40
    return red,blue


def check(exe,out):
    out.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=ROOT/"out",prefix="icon-check-") as root:
        folder=Path(root)/"Applications"
        fixtures(folder,exe)
        for scene,theme,threads in (("list","dark",8),("multi","light",8),("grid","dark",8),
                                     ("gallery","dark",8),("relaxed","light",1),("marks","dark",4)):
            png=out/(scene+".png")
            run(exe,"--headless-daemon","--shot",png,"--"+theme,"--scene",scene,
                "--width","1200","--height","750",folder,threads=threads)
            verify_png(png,1200,750)
            with Image.open(png) as im:
                if scene in ("grid","gallery"):
                    width=727/(3 if scene=="gallery" else 6)
                    spots=[(int(164+width*(col+.5)),143 if scene=="gallery" else 115) for col in range(3)]
                    radius=34 if scene=="gallery" else 17
                elif scene=="multi":
                    spots=[(int(177+727/3*col),94) for col in range(3)]
                    radius=9
                else:
                    height=25 if scene=="relaxed" else 20
                    spots=[(207,int(84+height*(row+.5))) for row in range(3)]
                    radius=9
                pixels=[colors(im,x,y,radius) for x,y in spots]
                print(scene,pixels,flush=True)
                assert all(red>7 for red,blue in pixels),pixels
                assert pixels[1][1]>=5 and pixels[0][1]==0,pixels
                if scene=="list":
                    for row in (3,4,5):
                        red,blue=colors(im,207,94+row*20,9)
                        assert red==0 and blue>=5, (row,red,blue)
    print("Verified local .exe, .lnk badge, .ico and fallback glyphs in six native layouts.")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("executable",type=Path)
    p.add_argument("--out",type=Path,default=ROOT/"out"/"icons")
    args=p.parse_args()
    check(args.executable.resolve(), args.out.resolve())
