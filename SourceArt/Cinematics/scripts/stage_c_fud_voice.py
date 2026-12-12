"""Stage C: Fud's Pocket TTS reference clips (10-20 s each), all cloned from audio/fud_voice_ref.wav so every mood is the same person."""
import os
from wgp_common import gen, OUT

REF = os.path.join(OUT, "audio", "fud_voice_ref.wav")
REF_TEXT = "Hello? Who's this? Golly... is this a ghost? Ma always said the phone could ring from the other side!"
CLONE = {"model_type": "qwen3_tts_base", "audio_prompt_type": "A", "audio_guide": REF, "alt_prompt": REF_TEXT,
         "model_mode": "english", "duration_seconds": 22}

LINES = {
 "neutral": "Well, howdy there. I'm Fud. I work the night shift here at the candy factory, mostly I sweep up and keep an eye on things. "
            "Mister Grubb says I'm real good at keepin' an eye on things. Is there somethin' you need me to do? I can do lots of stuff.",
 "excited": "Oh boy, oh boy! It worked! Did you hear that click? I did it! Golly, I really did it! Wait till I tell Granny! What do we do next, ghost?",
 "frightened": "Who's there? ... Ghost? Are you still there? I smell gasoline. It's awful dark over here, ghost. Please, please don't leave me in here.",
 "sleepy": "Mmm... huh? Who's calling? I was having the nicest dream... a great big lollipop... Hang on a minute. Where's my other shoe?",
 "happy": "Aw, shucks, thank you kindly, Mister Ghost! You're the nicest ghost I ever talked to. Well, you're the only ghost I ever talked to. "
          "But still! Hey, you want a jelly bean? Oh, right, you can't eat. That's okay, I'll eat one for you.",
 "nervous": "Okay... okay. Real careful. Mister Grubb said never to touch it. But ghosts know stuff, right? ... Right? Oh, my hands are all sweaty.",
}
if __name__ == "__main__":
    import sys
    for mood, text in LINES.items():
        if sys.argv[1:] and mood not in sys.argv[1:]:
            continue
        gen(dict(CLONE, prompt=text, seed=610+list(LINES).index(mood)), f"audio/retakes/{mood}.wav")
    print("STAGE C DONE", flush=True)
