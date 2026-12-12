"""Wan2.2 TI2V shots, rendered locally. Pass shot numbers to re-run a subset."""
import os
import sys
from pathlib import Path
from wgp_common import gen, OUT

# One action per shot. The score and performances are cut separately in edit.py.
shots = {
    1: "First person. Water pours in a thin clear stream from the tilted metal pitcher into a tumbler. Gentle ripples in the glass. Faint furnace shimmer. Steady hands and a locked viewpoint.",
    2: "First person. The right hand slowly tips the full glass to the right, spilling water through the iron grate. The left hand stays planted. The conveyor inches forward. Locked camera.",
    3: "The horned woman watches the worker pour, her eyes follow the stream of water. She leans forward slightly. Chains sway faintly. Warm practical light flickers over the brass. Natural movements.",
    4: "An imperious woman stares into the lens, raises one eyebrow and speaks quietly with dry amusement. Closeup, lips move naturally, subtle breathing. Black horns stay completely still. Orange embers drift behind her.",
    5: "The horned woman holds our gaze and snaps her raised fingers once on the left of frame. She tilts her chin and gives a knowing smile. Warm reflections shimmer on the black horns. Her face is always clearly visible. One stationary shot, subtle hand gesture.",
    6: "A bank of surveillance monitors flickers with a rolling horizontal line. Steady hands rest on the metal desk by the old phone. The red button glows. Very gentle camera push toward the center monitor.",
    7: "The man in a suit tips the red gasoline can, a thin stream of liquid splashes across the tiled floor. He looks over one shoulder furtively. Stationary camera.",
    8: "Locked off wide shot of a factory at night. Flames climb out of the windows and black smoke roils upward. Firelight reflections ripple on wet asphalt. Building, letters and fence remain fixed.",
    9: "The woman stares at the viewer, slowly shakes her head once and speaks with pity. The wrist holding the clipboard stays still. Embers rise from below, the pitcher tilts upright. Stationary camera.",
    10: "A small orange flame catches in the foreground and races across the puddle toward the red can. Reflections brighten across the tiles, a little dark smoke curls up. Stationary camera.",
    11: "Ceiling sprinklers blast water down onto the tiles. White steam billows up from extinguished flames, the red alarm light pulses in the background. The red can stays still. Stationary camera.",
    12: "The smiling man in the blanket waves his raised hand gently at the viewer. His eyes are sparkling with delight. Red lights flash across his face. The two men in the background stay still.",
    13: "The woman speaks softly with genuine admiration, her face softens into a smile. She turns her open palm outward directing us to look behind us. Warm light rises in her eyes, embers float past.",
    14: "A sleeping man holding a lollipop slumps on an old couch. Gentle breathing and the smallest nod of his head. His eyelids stay closed. The candy wrappers and hands stay put. The fluorescent tube flickers faintly. Locked camera.",
}
for n in (map(int, sys.argv[1:]) if sys.argv[1:] else shots):
    image = Path(OUT)/"refs/fud_asleep.png" if n == 14 else next((Path(OUT)/"keyframes_final").glob(f"{n:02d}_*.png"))
    opts = dict(model_type="ti2v_2_2", resolution=os.getenv("SM_SIZE", "960x544"),
                video_length=int(os.getenv("SM_FRAMES", "97")), num_inference_steps=int(os.getenv("SM_STEPS", "24")),
                seed=10019+n+(927 if n == 5 else 0)+int(os.getenv("SM_OFFSET", "0")), guidance_scale=4.5, flow_shift=5,
                image_start=str(image), image_prompt_type="S", batch_size=1,
                prompt=shots[n]+" Cinematic 35mm film, realistic restrained motion, preserve composition, identity and lighting, single uninterrupted shot.",
                negative_prompt="cut, scene transition, camera shake, morphing, extra limbs, extra fingers, new objects, distorted features, subtitles, watermark, illustration, blown highlights")
    result = gen(opts, f"renders/{n:02d}.mp4", force=bool(os.getenv("SM_FORCE")))
    if not result:
        raise RuntimeError(f"Shot {n} failed")
