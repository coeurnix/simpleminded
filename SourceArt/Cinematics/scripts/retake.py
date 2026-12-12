"""Generate candidate replacements in a separate directory for visual review."""
from pathlib import Path
from stage_b_keyframes_lib import IMG
from wgp_common import gen, OUT

frames = Path(OUT) / "keyframes_final"


def shot(n):
    return next(frames.glob(f"{n:02d}_*.png"))


fixes = [
    (2, [1], "Keep image 1's first person point of view exactly. Same worn hands, ragged grey cuffs, amber furnace, chains and brass conveyor. The pitcher has been set aside. The right hand now grips the full tumbler and starts tilting it over the narrow grate at the right, pouring a thin trickle of water away. His left hand steadies the brass holder. An empty glass approaches one position back. Exactly two hands."),
    (9, [3, 4], "From image 1 at the same eye height, frame the woman from image 2 waist up beside the glowing conveyor. A tumbler rim and brass holder at bottom center. Her left hand holds a black clipboard against her ribs. Her right index finger hovers above the clipboard. A faint pitying smile and a direct amber gaze. Preserve the horns, charcoal skin, business suit and messy bun."),
    (5, [4], "Reframe slightly wider to see horns and bun. Preserve the exact face, charcoal skin, crimson shirt and pinstriped business suit. Her raised charcoal right hand beside her face is poised to snap, thumb against middle fingertip, index finger relaxed above, ring and little finger folded. A single orange ember at the contact point, clear of her horns. The clipboard is lowered out of frame."),
    (12, [12, 7], "In image 1 keep the waving man's hair, beard, clothes, blanket and five-fingered hand. He looks directly at the camera, eyes wide open, cheeks lifted in a huge relieved happy grin. Leave the firefighter and engine. In the right midground include the smaller, slightly out of focus balding man from image 2, soaking wet in a rumpled tan suit with wrists cuffed together in front. Remove all lettering."),
    (13, [13, 4], "Image 1 is the composition. Match the charcoal grey skin from image 2 on her face, neck and both hands under a delicate gold rim light. Keep the smile, horns, slit pupils, collar cracks, suit and clipboard. Draw the extended hand back slightly and turn the open palm toward frame left to begin a gesture behind the viewer."),
]
for n, refs, text in fixes:
    settings = dict(IMG, seed=12430+n, image_refs=[str(shot(r)) for r in refs], video_prompt_type="I",
                    prompt=text + " Cinematic film still, natural anatomy, detailed textures, dramatic chiaroscuro, widescreen. No captions or logos.")
    gen(settings, f"retakes/{shot(n).name}")
