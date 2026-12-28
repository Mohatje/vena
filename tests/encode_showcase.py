"""Encode the README walkthroughs with FFmpeg (pip install imageio-ffmpeg).

Use the PNGs from tests/showcase.py. The app area is a native-size capture.
The strip underneath displays keys and instructions. Durations are editorial.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

import imageio_ffmpeg

from showcase import ROOT, SCENES

# Each instruction holds a group of consecutive screenshots for a number
# of 40 ms ticks per picture. Slower holds make the small text readable.
VIDEOS = {
    "panes": [
        (1, 38, "Harepath", "Two views of one folder"),
        (1, 36, "Ctrl + D", "Split the view to the right"),
        (1, 41, "Ctrl + 4", "Use Gallery in the new pane"),
        (1, 26, "Down", "Move one row down"),
        (1, 40, "Ctrl + Shift + Enter", "Zoom the active pane"),
        (1, 28, "Ctrl + Shift + Enter", "Restore the split"),
        (1, 30, "Ctrl + W", "Close the active pane"),
        (1, 47, "Ctrl + Shift + T", "Reopen the pane at the same file"),
        (1, 29, "Tab", "Focus the file list"),
        (6, 5, "/light", "Highlight matching names"),
        (1, 29, "Enter", "Keep the highlights"),
        (1, 46, "n", "Jump to the next match"),
        (1, 32, "Tab", "Return to the gallery"),
    ],
    "selection": [
        (1, 25, "Harepath", "Select and save a batch of photos"),
        (1, 20, "/", "Find names in this folder"),
        (1, 40, "light", "Four names match. Other files stay visible."),
        (1, 40, "Ctrl + Enter", "Select all four matches"),
        (1, 40, "Ctrl + S", "Save this selection in the current window"),
        (1, 35, "Backspace", "Open the parent folder"),
        (1, 36, "Alt + Left", "Go back to the photos"),
        (1, 50, "Ctrl + Shift + S", "Restore the four saved files"),
        (1, 38, "Ctrl + I", "Invert to select the other sixteen"),
        (1, 42, "Ctrl + Shift + I", "Select everything with the same extension"),
        (1, 49, "More", "Find these actions under Selection tools"),
    ],
    "copy": [
        (1, 35, "Harepath", "Copy between folders without overwriting files"),
        (21, 2, "Drag", "Start a selection in the row numbers"),
        (1, 25, "Release", "Four photos selected"),
        (1, 52, "Shift + F5", "Copy to the other pane. Two names already exist."),
        (1, 49, "Space", "Choose separately for each conflict"),
        (1, 49, "K", "Keep both versions of Airglow.jpg"),
        (1, 49, "S", "Skip Archipelago.jpg and finish the copy"),
        (1, 54, "Ctrl + J", "Check the transfer report"),
        (2, 29, "Up", "See the exact destination of each copy"),
    ],
}


def timestamp(ticks):
    seconds, cs = divmod(ticks*4, 100)
    return f"0:{seconds//60:02}:{seconds%60:02}.{cs:02}"


def encode(frames, output, label, work):
    width, h, _, count = SCENES[label]
    height = h+66
    key_width = round(width*0.215)
    sub = f"""[Script Info]
ScriptType: v4.00+
PlayResX: {width}
PlayResY: {height}
ScaledBorderAndShadow: yes
[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Key,Consolas,25,&H006876FF,&HFFFFFF,&H000000,&H000000,-1,0,0,0,100,100,0,0,1,0,0,5,0,0,0,1
Style: Text,Segoe UI Semibold,26,&H00F6F5F5,&HFFFFFF,&H000000,&H000000,0,0,0,0,100,100,0,0,1,0,0,4,0,0,0,1
[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
"""
    shots = ["ffconcat version 1.0"]
    ticks = frame = 0
    for n, duration, key, title in VIDEOS[label]:
        for _ in range(n):
            source = frames/f"{label}-{frame}.png"
            shutil.copyfile(source, work/f"{frame}.png")
            shots.extend([f"file {frame}.png", f"duration {duration/25:.2f}"])
            frame += 1
        end = ticks+n*duration
        for style, x, text in [("Key", key_width//2, key), ("Text", key_width+24, title)]:
            pos = fr"{{\pos({x},{h+34})}}"
            sub += f"Dialogue: 0,{timestamp(ticks)},{timestamp(end)},{style},,0,0,0,,{pos}{text}\n"
        ticks = end
    assert frame==count
    shots.append(f"file {frame-1}.png")
    (work/"frames.txt").write_text("\n".join(shots)+"\n", encoding="ascii")
    (work/"keys.ass").write_text(sub, encoding="utf-8")
    filters = (f"fps=25,pad=iw:{height}:0:0:color=0x202024,"
               f"drawbox=x=0:y={h}:w=iw:h=1:color=0x444448:t=fill,"
               f"drawbox=x={key_width}:y={h+15}:w=1:h=36:color=0x55555a:t=fill,"
               f"ass=keys.ass,trim=end_frame={ticks}")
    command = [imageio_ffmpeg.get_ffmpeg_exe(), "-nostdin", "-v", "error", "-y",
               "-f", "concat", "-safe", "1", "-i", "frames.txt", "-an"]
    subprocess.run([*command, "-vf", filters, "-c:v", "libx264", "-threads", "4", "-crf", "14",
                    "-pix_fmt", "yuv420p", "-preset", "medium", "-movflags", "+faststart",
                    output/f"{label}.mp4"], cwd=work, check=True)
    # Quantize the original RGB captures, avoiding the H.264 round trip.
    gif = filters + (",fps=10,scale=864:-2:flags=lanczos,split[a][b];"
                     "[a]palettegen=stats_mode=full[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle")
    subprocess.run([*command, "-filter_complex", gif, "-loop", "0", output/f"{label}.gif"],
                   cwd=work, check=True)
    print(f"{label}  {ticks/25:.2f} s  {width} x {height}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--frames", type=Path, default=ROOT/"out/showcase")
    parser.add_argument("--output", type=Path, default=ROOT/"out/demo")
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(exist_ok=True, parents=True)
    for name in VIDEOS:
        with tempfile.TemporaryDirectory(dir=ROOT/"out", prefix="captions-") as work:
            encode(args.frames, output, name, Path(work))
    for src, dest in [("panes-16", "workspace"), ("search-3", "search"),
                      ("copy-29", "history"), ("tabs-2", "tabs"), ("folders-2", "folders")]:
        shutil.copyfile(args.frames/f"{src}.png", output/f"{dest}.png")


if __name__=="__main__":
    main()
