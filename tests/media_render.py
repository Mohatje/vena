"""Check actual GPU pixels for ordering, orientation, bad media and wide layouts."""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from PIL import Image, ImageOps

from smoke import ROOT, run, verify_png


def close(actual, expected, tolerance=7):
    return max(abs(a-b) for a,b in zip(actual, expected)) <= tolerance


def capture(exe, temp, folder, scene="grid", w=1200, h=750, threads=16, light=False, software=False):
    png = temp / "readback.png"
    run(exe, "--headless-daemon", "--shot", png, "--scene", scene,
        "--width", str(w), "--height", str(h), "--light" if light else "--dark",
        *(["--software"] if software else []), folder, threads=threads)
    verify_png(png, w, h)
    with Image.open(png) as result:
        return result.convert("RGB")


def color(i):
    return (35 + i*31 % 210, 45 + i*53 % 200, 30 + i*127 % 215)


def cells(im, count, scene):
    # Deliberately independent of the app's cache and reporting counters.
    w, h = im.size
    split = scene == "grid-split"
    bar = 156 if w >= (920 if split else 718) else 0
    side = 0 if split or scene == "grid-wide" or w-bar < 762 else max(242,min(420,w/4))
    pane = (w-bar-3)/2 if split else w-bar-2-(side+1 if side else 0)
    cols = max(1,int((pane-14)/120))
    lines = max(1,int((h-107)/80))
    top = max(0,(count+cols-1)//cols-lines)*cols if scene == "grid-end" else 0
    for p in range(2 if split else 1):
        for i in range(min(count-top, lines*cols)):
            x = round(bar+8+p*(pane+1)+(i%cols+0.5)*(pane-14)/cols)
            yield (x, 115+80*(i//cols)), i+top


def test_grids(exe, temp, full):
    folder = temp / "Tiles — présélection"
    folder.mkdir()
    count = 793 if full else 89
    for i in range(count):
        ext = ("png","jpg","bmp","webp")[i%4]
        Image.new("RGB", (192,112), color(i)).save(folder/f"Frame {i:04}.{ext}", quality=94)
    cases = [("grid",1200,750,1), ("grid-marks",1200,750,2), ("grid-end",1200,750,4),
             ("grid",590,360,3), ("grid-wide",1200,750,8), ("grid-split",1200,750,16)]
    if full:
        cases += [("grid-wide",3840,2160,16), ("grid-split",3840,2160,16),
                  ("grid",1920,1080,6)]
    for index,(scene,w,h,threads) in enumerate(cases):
        im = capture(exe,temp,folder,scene,w,h,threads,index%2==1,
                     os.name=="nt" and index==3)
        seen = 0
        for xy,i in cells(im,count,scene):
            actual=im.getpixel(xy)
            assert close(actual,color(i)), (scene,im.size,threads,xy,i,actual,color(i))
            seen += 1
        print("verified",scene,im.size,threads,"threads",seen,"cells",flush=True)


def quadrants(w,h):
    sample = Image.new("RGB",(w,h))
    for i,c in enumerate([(245,30,30),(25,220,40),(20,40,245),(235,215,25)]):
        x,y = i%2*(w//2), i//2*(h//2)
        sample.paste(c, (x,y,x+w//2,y+h//2))
    return sample


def compare_corners(im, xy, reference, label, tolerance=22):
    # Never sample shared chroma boundaries, label text or glyphs.
    for a,b in [(1,1),(3,1),(1,3),(3,3)]:
        expected = reference.getpixel((reference.width*a//4, reference.height*b//4))
        actual = im.getpixel((xy[0]+(a-2)*10,xy[1]+(b-2)*10))
        assert close(actual,expected,tolerance), (label,xy,a,b,actual,expected)


def test_orientation(exe,temp):
    folder=temp/"Orientation"
    folder.mkdir()
    sample=quadrants(720,460)
    for code in range(1,9):
        exif=Image.Exif()
        exif[274]=code
        sample.save(folder/f"test-{code}.jpg",exif=exif,quality=95)
    im=capture(exe,temp,folder)
    for xy,i in cells(im,8,"grid"):
        with Image.open(folder/f"test-{i+1}.jpg") as encoded:
            compare_corners(im,xy,ImageOps.exif_transpose(encoded),i+1)
    print("verified all eight EXIF orientations",flush=True)


def test_reduction(exe,temp):
    # A one-pixel sample can turn a fine texture into spurious high-contrast
    # patterns. Probe the actual rendered GPU cells, away from their edges.
    from PIL import ImageStat
    folder=temp/"Fine detail"
    folder.mkdir()
    width,height=3840,2160
    for n,period in enumerate([3,5,9,11]):
        lines=[bytes(28+198*((x//period+phase)%2) for x in range(width)) for phase in (0,1)]
        data=b"".join(lines[y//period%2] for y in range(height))
        sample=Image.frombytes("L",(width,height),data).convert("RGB")
        for ext in ["jpg","png"]:
            sample.save(folder/f"detail-{n}.{ext}",quality=95,compress_level=1)
    im=capture(exe,temp,folder)
    for (x,y),i in cells(im,8,"grid"):
        stats=ImageStat.Stat(im.crop((x-36,y-19,x+37,y+20)))
        assert 115 < stats.mean[0] < 141 and stats.stddev[0] < 9,(i,stats.mean,stats.stddev)
    print("verified high-frequency JPEG and PNG reductions",flush=True)


def test_platform(exe,temp):
    folder=temp/"Platform codecs"
    folder.mkdir()
    sample=quadrants(720,460)
    for i,ext in enumerate(["avif","tiff"]):
        sample.save(folder/f"test-{i}.{ext}",quality=95)
    im=capture(exe,temp,folder)
    for xy,i in cells(im,2,"grid"):
        # Windows' installed AVIF decoder shifts saturated color bars by
        # up to 33 channel levels, including in an independent WIC read.
        # Check quadrant identity and orientation, not ICC proofing.
        compare_corners(im,xy,sample,("AVIF","TIFF")[i],40 if i==0 else 4)
    print("verified installed AVIF and TIFF codecs",flush=True)


def test_damaged(exe,temp):
    folder=temp/"Broken"
    folder.mkdir()
    (folder/"00.jpg").write_bytes(b"\xff\xd8\xff\xe1\xff\xffExif\0\0II\x2a\0")
    (folder/"01.png").write_bytes(b"\x89PNG\r\n\x1a\n"+struct.pack(">I",13)+b"IHDR"+b"\x7f"*28)
    (folder/"02.jpg").write_bytes(b"")
    (folder/"03.webp").write_bytes(b"RIFF"+b"\xff"*4+b"WEBPVP8 "+b"\0"*17)
    with (folder/"04.jpg").open("xb") as file:
        file.truncate(24*1024*1024+1)
    (folder/"05.mp4").write_bytes(b"\0\0\0\x10ftypmp42"+b"\0"*40)
    Image.new("RGB",(200,140),color(6)).save(folder/"06.png")
    im=capture(exe,temp,folder)
    assert close(im.getpixel((225,195)),color(6))
    print("verified damaged, zero-length and oversized files leave other thumbnails usable",flush=True)

def test_video(exe,temp):
    import imageio_ffmpeg
    folder=temp/"Clips"
    folder.mkdir()
    cmd=[imageio_ffmpeg.get_ffmpeg_exe(),"-nostdin","-v","error"]
    source=temp/"sample.png"
    quadrants(640,354).save(source)
    raw=folder/"00.mp4"
    # Tag the RGB test chart and the actual YUV conversion explicitly. An
    # untagged video leaves ColorSync and FFmpeg free to infer different
    # primaries, transfer curves and matrices from the clip dimensions.
    subprocess.run([*cmd,"-loop","1","-i",source,"-frames:v","18","-an","-c:v","libx264",
                    "-vf","scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
                    "-colorspace","bt709","-color_primaries","bt709","-color_trc","iec61966-2-1",
                    "-color_range","tv","-threads","2",raw],check=True)
    for i,angle in enumerate([90,180,270],1):
        subprocess.run([*cmd,"-display_rotation:v:0",str(angle),"-i",raw,
                        "-c","copy",folder/f"0{i}.mp4"],check=True)
    if os.name=="nt":
        subprocess.run([*cmd,"-loop","1","-i",source,"-frames:v","54","-an","-c:v","libx264",
                        "-vf","drawbox=color=black:t=fill:enable='lt(t,0.65)'","-g","12","-pix_fmt","yuv420p",
                        "-threads","2",folder/"04.mp4"],check=True)
    im=capture(exe,temp,folder)
    if os.name=="nt":
        compare_corners(im,list(cells(im,5,"grid"))[4][0],quadrants(640,354),"black intro")
    for xy,i in cells(im,4,"grid"):
        buf=subprocess.check_output([*cmd,"-i",folder/f"0{i}.mp4","-frames:v","1","-an",
                                      "-pix_fmt","rgb24","-f","rawvideo","-"])
        reference=Image.frombytes("RGB",(354,640) if i%2 else (640,354),buf)
        compare_corners(im,xy,reference,f"video rotation {i*90}")
    print("verified video colors, row padding and four rotation states",flush=True)


def checks(exe,full,videos,formats):
    (ROOT/"out").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="Harepath media ",dir=ROOT/"out") as t:
        temp=Path(t)
        test_grids(exe,temp,full)
        test_orientation(exe,temp)
        test_damaged(exe,temp)
        if os.name=="nt":
            test_reduction(exe,temp)
        if formats:
            test_platform(exe,temp)
        if videos:
            test_video(exe,temp)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe",type=Path)
    parser.add_argument("--full",action="store_true",help="also test screens with over 700 visible cells")
    parser.add_argument("--videos",action="store_true",help="requires imageio-ffmpeg and native H.264 support")
    parser.add_argument("--formats",action="store_true",help="requires installed AVIF and TIFF support")
    options=parser.parse_args()
    checks(options.exe.resolve(),options.full,options.videos,options.formats)
