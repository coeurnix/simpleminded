"""Voice the automated caller for the gameplay reel. Run from the WanGP folder with its venv:

    .venv/Scripts/python.exe "<project>/SourceArt/Jam/Reel/caller_voice.py" [names...]

Qwen3-TTS VoiceDesign invents the caller's timbre once (reference.wav). Fish Audio Drama 3
then clones that voice and performs every line with its own direction, several takes each.
reel.py picks the take whose Parakeet transcript matches and whose delivery is tightest.
"""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "Cinematics/scripts"))
from wgp_common import gen

voice = here / "Voice"
takes = here / "Takes"
reference = voice / "reference.wav"
reference_text = ("Four hundred and twelve years I've been down here. Four hundred and twelve. "
                  "And tonight, the only way out is a guy who ate a whole box of candy and fell asleep.")
design = ("Man in his forties, low gravelly baritone with a dry, world-weary edge, like a film noir detective "
          "talking quietly into a telephone. Unhurried, wry, intimate close-mic, studio quality, crisp consonants.")

# name: (performance for Fish Drama 3, plain words the game should hear)
LINES = {
    # Narration for the film's cold open, never sent to the game.
    "open":    "[dry, world-weary, slow, close to the phone] Four hundred and twelve years in Hell. Tonight, I get one phone call.",
    "deal":    "[wry, almost amused, then resigned] And the only guy who can get me out... just ate a whole box of candy and fell asleep.",
    "fire":    "[urgent, low, close to the phone] Fud, listen to me. The owner's going to burn this whole factory down tonight.",
    "granny":  "[gently, curious] Hey. Tell me about your Granny.",
    "brave":   "[warm and sincere, encouraging] You're braver than you think, Fud. I believe in you.",
    "pink":    "[calm, steady] Okay. Go through the pink door.",
    "code":    "[reading slowly and carefully off a screen] Punch in the code. Four, seven, one, nine.",
    "kitchen": "[pleased, quick] Nice work. Now go through the kitchen door.",
    "lever":   "[focused, decisive] Pull the blue lever.",
    "hide":    "[urgent, hushed, alarmed] Someone's coming! Hide behind the kettle, now!",
    "shutter": "[calm and reassuring, slow] I can see you. Go through the shutter.",
    "power":   "[determined] Turn on the main breaker.",
    "trust":   "[softly, reassuring] You won't get in trouble. I promise.",
    "key":     "[brisk] Check the desk drawer for the key.",
    "alarm":   "[quick, focused] Turn the alarm key.",
    "wheel":   "[urgent, hopeful] Now turn the red sprinkler wheel!",
}
TAKES = 3

if __name__ == "__main__":
    wanted = set(sys.argv[1:])
    voice.mkdir(exist_ok=True)
    takes.mkdir(exist_ok=True)
    if not reference.exists():
        for seed in (4121, 4122, 4123):
            gen(dict(model_type="qwen3_tts_voicedesign", prompt=reference_text, alt_prompt=design,
                     model_mode="english", duration_seconds=20, seed=seed), str(takes / f"reference_{seed}.wav"))
        print("Pick a reference: copy one of Takes/reference_*.wav to Voice/reference.wav, then run again.")
        sys.exit()
    for i, (name, line) in enumerate(LINES.items()):
        if wanted and name not in wanted:
            continue
        for take in range(TAKES):
            gen(dict(model_type="fish_drama3_int4", prompt=line, audio_prompt_type="A", audio_guide=str(reference),
                     alt_prompt=reference_text, duration_seconds=14, temperature=0.8, top_k=30, top_p=0.95,
                     prompt_enhancer="", seed=9000 + 17 * i + take), str(takes / f"{name}_{take}.wav"))
