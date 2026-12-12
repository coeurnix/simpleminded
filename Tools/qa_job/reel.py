"""Edit a -smtest -smrescue -smrecord run. Use --markers to locate cuts.

Example: python Tools/qa_job/reel.py --ranges 0-25 92-120 140-201
The edit uses only the game viewport and in-game master bus. Review before sharing.
"""
from pathlib import Path
import argparse
import re
from datetime import datetime
import subprocess as sp

project = Path(__file__).resolve().parents[2]
saved = project / "Saved"
parser = argparse.ArgumentParser()
parser.add_argument("--run", type=Path)
parser.add_argument("--log", type=Path, default=saved / "rescueFinal.log")
parser.add_argument("--markers", action="store_true")
parser.add_argument("--ranges", nargs="+", default=[])
parser.add_argument("--out", type=Path, default=saved / "Simpleminded_Gameplay.mp4")
args = parser.parse_args()
folder = args.run or max((saved / "Reels").iterdir())
frames = sorted((int(p.stem)/1000, p) for p in folder.glob("*.jpg") if p.stem.isdigit())
print(folder.name, len(frames), "frames through", frames[-1][0], "seconds")
if args.markers:
    origin = None
    for line in args.log.read_text(encoding="utf8", errors="replace").splitlines():
        match = re.match(r"^\[([\d.:-]+)\].*LogSimpleminded: (\[(?:Reel|TEST|TURN|ACTION|END|CALL)\].*)", line)
        if not match:
            continue
        now = datetime.strptime(match[1], "%Y.%m.%d-%H.%M.%S:%f")
        message = match[2]
        if "[Reel] Recording started" in message:
            origin = now
        if origin:
            print("%6.1f" % (now-origin).total_seconds(), message[:125])
if not args.ranges:
    raise SystemExit(0)

ff = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"]
clips = []
audio = folder / "Game.wav"
if not audio.exists():
    raise FileNotFoundError(audio)
duration = float(sp.check_output(["ffprobe", "-v", "error", "-show_entries", "format=duration",
                                  "-of", "csv=p=0", audio]))
if abs(duration - frames[-1][0]) > 1.5:
    print("Check audio sync before sharing. Audio length", duration)
for i, span in enumerate(args.ranges):
    start, end = map(float, span.split("-"))
    if not 0 <= start < end <= frames[-1][0]+.1:
        raise ValueError(span)
    names = [x for x in frames if start <= x[0] < end]
    start = names[0][0]
    timeline = folder / "timing.ffconcat"
    with timeline.open("w", encoding="ascii") as f:
        print("ffconcat version 1.0", file=f)
        for (at, path), (next_time, _) in zip(names, names[1:]+[(end, None)]):
            print(f"file {path.name}\noption framerate 1000\nduration {next_time-at:.3f}", file=f)
        print("file", names[-1][1].name, "\noption framerate 1000", file=f)
    sec = end-start
    clip = folder / f"cut{i:02}.mkv"
    sp.run(ff+["-f", "concat", "-safe", "0", "-i", timeline, "-ss", str(start), "-i", audio,
               "-t", str(sec), "-vf", f"fps=30,format=yuv420p,fade=t=in:d=0.13,fade=t=out:st={sec-.14}:d=0.13",
               "-af", f"afade=t=in:d=0.05,afade=t=out:st={sec-.1}:d=0.09", "-ar", "48000", "-ac", "2",
               "-c:a", "pcm_s16le", "-c:v", "libx264", "-crf", "16", "-threads", "6", "-preset", "fast", clip],
           check=True)
    clips.append(clip)
edit = folder / "cuts.ffconcat"
edit.write_text("".join("file "+p.name+"\n" for p in clips), encoding="ascii")
sp.run(ff+["-f", "concat", "-safe", "0", "-i", edit, "-c:v", "copy",
           "-af", "loudnorm=I=-17:LRA=12:TP=-1.5", "-c:a", "aac", "-b:a", "224k",
           "-ar", "48000", "-movflags", "+faststart", args.out], check=True)
print(args.out)
