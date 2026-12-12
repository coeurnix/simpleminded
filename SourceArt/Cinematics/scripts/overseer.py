"""Clone the local reference for the actual English game strings. No remote API."""
import re
from pathlib import Path
from wgp_common import gen, OUT

src = Path(OUT).parents[1] / "Source" / "Simpleminded"
data = (src / "SMGameData.cpp").read_text(encoding="utf-8")
player = (src / "SMPlayerController.cpp").read_text(encoding="utf-8")
lines = {}
for n, groups in enumerate(re.findall(r'I\.HintText = TEXT\((.*?)\);', data, re.S), 1):
    lines[f"Hint_{n}"] = ''.join(re.findall(r'"([^"]*)"', groups))
for minute, text in re.findall(r'case (\d+):\s*return TEXT\("([^"]+)"\);', data.split('TimeWarningText(')[1]):
    lines["Time_"+minute] = text
assert len(lines) == 8, lines
for n, text in enumerate(re.findall(r'L\([0-9.]+f, TEXT\("THE OVERSEER"\), TEXT\("([^"]+)"\)', player)):
    lines[["Win_1", "Win_2", "Lose_1", "Lose_2"][n] if n < 4 else f"Intro_{n-3}"] = text
assert len(lines) >= 16
for i, (name, text) in enumerate(lines.items()):
    settings = dict(model_type="qwen3_tts_base", audio_prompt_type="A",
                    audio_guide=str(Path(OUT) / "audio/demon_voice_ref.wav"),
                    alt_prompt="Well, well. Four hundred and twelve years of pouring water, darling. I almost admire the dedication. Almost.",
                    model_mode="english", duration_seconds=26, seed=8240+i, prompt=text.replace("Mr.", "Mister"))
    gen(settings, "audio/overseer/"+name+".wav")
