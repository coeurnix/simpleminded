"""Stage B demon re-roll: distinct angles/poses per shot (the ref image otherwise pins the same pose), one gesture each."""
import os
from stage_b_keyframes_lib import IMG, STYLE, HELL
from wgp_common import gen, OUT

DEMON = os.path.join(OUT, "refs", "demon_portrait.png")
D = ("The woman in image 1: keep only her identity (same face, charcoal-grey skin, black ram horns, amber eyes, black pinstripe suit, "
     "crimson shirt). Do NOT copy the pose, framing or background of image 1; use a completely new camera angle and composition. "
     "Anatomically correct: exactly two arms and two hands. ")
SHOTS = {
 "04_overseer_closeup": "Extreme close-up of her face from a low three-quarter angle, turned slightly to the left, one eyebrow raised, "
    "a slow seductive smirk, ember light from below, background a soft black blur.",
 "05_overseer_snap": "Waist-up shot from her right side, she lifts her right hand beside her face and snaps her fingers, a small burst "
    "of orange sparks at her fingertips; her left arm hangs relaxed at her side out of frame. She holds no objects.",
 "09_overseer_disappointed": "High-angle shot looking down at her standing alone in a dark empty foundry, she turns her face away in "
    "contempt, arms folded across her chest, cold blue-grey light mixed with dim red embers.",
 "13_overseer_pleased": "Medium shot from the front-left, she leans back against a black iron railing, head tilted, laughing warmly "
    "with genuine approval, both hands resting on the railing, warm golden light falling on her face.",
}
for name, p in SHOTS.items():
    for seed in (101, 202):
        gen(dict(IMG, seed=seed, image_refs=[DEMON], video_prompt_type="I", prompt=D + p + HELL + STYLE),
            f"keyframes_demon_try/{name}_s{seed}.png", force=True)
print("DEMON DONE", flush=True)
