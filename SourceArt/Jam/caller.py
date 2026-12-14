"""Run with the local WanGP environment. The caller follows the rescue test verbatim."""
from pathlib import Path
import sys
here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "Cinematics/scripts"))
from wgp_common import gen
ref = here / "Voice/caller.wav"
line = "Hey, stay with me. I can see you on the camera. There's a door on your left. Just take a breath and listen to my voice."
design = "Young American woman, clear and warm mid-register voice, natural conversational delivery, focused, anxious but reassuring, like an emergency dispatcher guiding a frightened friend. Close mic, studio quality, crisp consonants."
assert gen(dict(model_type="qwen3_tts_voicedesign", prompt=line, alt_prompt=design, model_mode="english", duration_seconds=16, seed=752), str(ref))
lines = dict(work="Do you work here?", recall="What did I just ask you?", pink="Go through the pink door.",
 code="Enter the code. Four, seven, one, nine.", kitchen="Go through the kitchen door.",
 lever="Pull the blue lever.", hide="Hide behind the kettle!", shutter="Go through the shutter.",
 trust="You won't get in trouble.", power="Turn on the main breaker.", key="Look in the desk drawer for the key.",
 alarm="Turn the alarm key.", wheel="Turn the red sprinkler wheel.")
for i,(name,text) in enumerate(lines.items()):
    if len(sys.argv)>1 and name not in sys.argv[1:]: continue
    assert gen(dict(model_type="qwen3_tts_base", audio_prompt_type="A", audio_guide=str(ref), alt_prompt=line,
        prompt=text, model_mode="english", duration_seconds=9, seed=786+i), str(ref.with_name(name+".wav")))
