"""Overseer hints for Grubb's rounds and the blackout (named files; overseer.py numbers the older hints)."""
import re, subprocess as sp
from pathlib import Path
from wgp_common import gen, OUT

src = Path(OUT).parents[1] / "Source" / "Simpleminded" / "SMGameData.cpp"
data = src.read_text(encoding="utf-8")
hints = [''.join(re.findall(r'"([^"]*)"', g)) for g in re.findall(r'I\.HintText = TEXT\((.*?)\);', data, re.S)]
lines = {"Hint_Patrol": next(h for h in hints if h.startswith("Hear that? Footsteps")),
         "Hint_Dark": next(h for h in hints if h.startswith("Grubb killed the lights"))}
out = Path(OUT).parent / "Audio" / "VO"
out.mkdir(exist_ok=True)
for i, (name, text) in enumerate(lines.items()):
    settings = dict(model_type="qwen3_tts_base", audio_prompt_type="A",
                    audio_guide=str(Path(OUT) / "audio/demon_voice_ref.wav"),
                    alt_prompt="Well, well. Four hundred and twelve years of pouring water, darling. I almost admire the dedication. Almost.",
                    model_mode="english", duration_seconds=26, seed={"Hint_Patrol": 8351, "Hint_Dark": 8341}[name], prompt=text.replace("Mr.", "Mister"))
    take = gen(settings, "audio/overseer/" + name + ".wav")
    # Same mastering as master_voices.py for the Overseer.
    sp.run(["ffmpeg", "-loglevel", "error", "-y", "-i", take, "-af", "highpass=f=64,loudnorm=I=-19:LRA=10:TP=-3",
            "-ar", "24000", "-ac", "1", "-c:a", "pcm_s16le", str(out / ("VO_" + name + ".wav"))], check=True)
    print(name, text)
