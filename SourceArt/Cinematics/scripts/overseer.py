"""Clone the local reference for the actual English game strings. No remote API."""
import re, sys
from pathlib import Path
from wgp_common import gen, OUT

src = Path(OUT).parents[1] / "Source" / "Simpleminded"
data = (src / "SMGameData.cpp").read_text(encoding="utf-8")
player = (src / "SMPlayerController.cpp").read_text(encoding="utf-8")
lines = {}
for n, groups in enumerate(re.findall(r'I\.HintText = TEXT\((.*?)\);', data, re.S), 1):
    lines[["Hint_1","Hint_2","Hint_3","Hint_Patrol","Hint_Dark","Hint_4"][n-1]] = ''.join(re.findall(r'"([^"]*)"', groups))
for minute, text in re.findall(r'case (\d+):\s*return TEXT\("([^"]+)"\);', data.split('TimeWarningText(')[1]):
    lines["Time_"+minute] = text
assert len(lines) == 10, lines
for n, text in enumerate(re.findall(r'L\([0-9.]+f, TEXT\("THE OVERSEER"\), TEXT\("([^"]+)"\)', player)):
    lines[f"Intro_{n+1}" if n < 4 else ["Win_1", "Win_2", "Lose_1", "Lose_2"][n-4]] = text
assert len(lines) == 18
for i, (name, text) in enumerate(sorted(lines.items(), key=lambda item: not item[0].startswith("Intro"))):
    if len(sys.argv) > 1 and name not in sys.argv[1:]:
        continue
    settings = dict(model_type="qwen3_tts_base", audio_prompt_type="A",
                    audio_guide=str(Path(OUT) / "audio/demon_voice_ref.wav"),
                    alt_prompt="Well, well. Four hundred and twelve years of pouring water, darling. I almost admire the dedication. Almost.",
                    model_mode="english", duration_seconds=26, seed=8240+i, prompt=text.replace("Mr.", "Mister"))
    if not gen(settings, "audio/overseer/"+name+".wav", force=True):
        raise RuntimeError(name)
