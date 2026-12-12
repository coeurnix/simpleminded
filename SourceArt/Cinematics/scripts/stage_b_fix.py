"""Stage B fixes: re-roll shots that broke the rules."""
from stage_b_keyframes_lib import IMG, STYLE, HELL
from wgp_common import gen
gen(dict(IMG, seed=777, prompt="An empty radiant white marble stairway seen straight on from its foot, rising through red infernal darkness and "
    "drifting embers into brilliant golden-white heavenly light and soft clouds at the top. The stairway is completely empty: "
    "no person, no figure, no silhouette anywhere in the image." + HELL + STYLE), "keyframes_qwen/14_stairway.png", force=True)
gen(dict(IMG, seed=4242, prompt="Close-up of the tiled floor of a dark candy factory kitchen at night: a small natural orange and yellow "
    "fire catches in a puddle of spilled gasoline beside a red jerry can, warm firelight on white floor tiles, wisps of grey smoke. "
    "No people." + STYLE), "keyframes_qwen/10_fire_starts.png", force=True)
print("FIX DONE", flush=True)
