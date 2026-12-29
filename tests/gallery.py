"""Capture authentic Blood frames with a reproducible project tree."""
import argparse
from pathlib import Path
import shutil
import tempfile

from smoke import ROOT, run, verify_png


def capture(exe, gallery):
    gallery.mkdir(exist_ok=True, parents=True)
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/"out", prefix="frames-") as directory:
        # A long, reproducible path exercises elision without exposing the
        # checkout's parent folders in the status bar of captured frames.
        projects = (Path(directory)/"Workspace"/"Studio"/"Engineering"/"Developer Tools"/
                    "Desktop Applications"/"Native Apps"/"Blood"/"Projects")
        for workspace in ("Archive","Benchmarks","Design","Media","Notes","Releases"):
            (projects/workspace).mkdir(parents=True)
        repo = projects/"Harepath"
        for name in ("src","native","tests","scripts"):
            shutil.copytree(ROOT/name, repo/name,ignore=shutil.ignore_patterns("__pycache__"))
        for name in ("package.blood","package.lock","README.md","DESIGN.md","LICENSE","RELEASE.md","VERSION"):
            if (ROOT/name).is_file():
                shutil.copyfile(ROOT/name,repo/name)
        for label,scene,theme,width,height,folder in (
            ("windows","list","dark",1280,790,"src/main.blood"),
            ("light","list","light",1110,630,"src/journey_tests.blood"),
            ("split","split","dark",1280,790,"src/main.blood"),
            ("panes","panes","dark",1280,790,"src/main.blood"),
            ("pane-menu","pane-menu","light",1110,630,"src"),
            ("pane-zoom","pane-zoom","dark",850,510,"src"),
            ("grid","grid","light",1100,680,"src"),
            ("commands","commands","dark",1140,700,"src"),
            ("min","commands","dark",590,360,"src"),
            ("narrow","split","light",590,360,"src"),
            ("menu","menu","light",1100,620,"native"),
            ("filter","filter","dark",1120,620,"src"),
            ("find","find","dark",1200,750,"src"),
            ("highlight","highlight","light",990,590,"src"),
            ("multi","multi","dark",1200,750,"src"),
            ("appearance","appearance","dark",590,360,"src"),
            ("columns","columns","light",930,590,"src"),
            ("metadata","metadata","dark",1200,750,"src"),
            ("views","views","dark",1200,750,"src"),
            ("rename","rename","dark",850,510,"src/model.blood"),
            ("path","path","dark",960,550,"src"),
            ("tabs","tabs","light",780,490,"src"),
            ("marquee","marquee","dark",1040,680,"src"),
            ("tile-selection","tile-selection","light",1030,660,"src"),
            ("marks","marks","dark",1040,680,"src"),
            ("overview","marks","dark",1200,750,"src"),
        ):
            png = gallery/(label+".png")
            run(exe,"--headless-daemon","--shot",png,"--"+theme,"--scene",scene,
                "--width",str(width),"--height",str(height),repo/folder)
            verify_png(png,width,height)
            print(label,flush=True)
        # Use the app's own PNG as a preview fixture. Include awkward real
        # names and a second dotfile that must remain hidden in this scene.
        assets = repo/"Review"
        assets.mkdir()
        (assets/"Archive").mkdir()
        for name in ("windows","split","commands","grid"):
            shutil.copyfile(gallery/(name+".png"),assets/(name+".png"))
        for name in ("Résumé — København.md","報告 02.csv","🧾 2026.txt",
                     "A long filename "+"with details "*10+".pdf", ".env", ".ignored"):
            (assets/name).write_text("Harepath test document\nlocal preview\n",encoding="utf-8")
        (assets/"broken.png").write_bytes(b"not an image")
        png = gallery/"gallery.png"
        run(exe,"--headless-daemon","--shot",png,"--dark","--scene","gallery",
            "--width","1190","--height","710",assets)
        verify_png(png,1190,710)
        print("gallery",flush=True)
        for label,file in (("image","windows.png"),("hidden",".env"),("malformed","broken.png")):
            png = gallery/(label+".png")
            run(exe,"--headless-daemon","--shot",png,"--dark",
                "--width","1190","--height","540",assets/file)
            verify_png(png,1190,540)
            print(label,flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("executable",type=Path)
    p.add_argument("--out",type=Path,default=ROOT/"out"/"gallery")
    args=p.parse_args()
    capture(args.executable.resolve(), args.out.resolve())
