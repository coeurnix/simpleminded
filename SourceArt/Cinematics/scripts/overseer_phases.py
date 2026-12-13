"""Regenerate the patrol and radio hints using the canonical cue list."""
from pathlib import Path
import subprocess as sp
import sys

here = Path(__file__).resolve().parent
names = ["Hint_Patrol", "Hint_Dark"]
sp.run([sys.executable, here / "overseer.py", *names], check=True)
for name in names:
    take = here.parent / "audio/overseer" / (name + ".wav")
    out = here.parents[1] / "Audio/VO" / ("VO_" + name + ".wav")
    sp.run(["ffmpeg", "-loglevel", "error", "-y", "-i", take, "-af", "highpass=f=64,loudnorm=I=-19:LRA=10:TP=-3",
            "-ar", "24000", "-ac", "1", "-c:a", "pcm_s16le", out], check=True)
