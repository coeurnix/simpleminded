"""Stage B merge: final keyframes = best of GPT (Codex imagegen) and Qwen, with GPT frames cleaned by Qwen image edit."""
import os, shutil
from stage_b_keyframes_lib import IMG
from wgp_common import gen, OUT

GPT = os.path.join(OUT, "keyframes_gpt_rejected")
QWEN = os.path.join(OUT, "keyframes")
FINAL = "keyframes_final"
os.makedirs(os.path.join(OUT, FINAL), exist_ok=True)

KEEP_QWEN = ["02_line_empty", "12_fud_rescued"]
KEEP_GPT = ["06_cctv_booth", "07_grubb_gascan", "08_factory_burning", "10_fire_starts", "11_sprinklers",
            "14_stairway", "15_ascend", "16_menu_background"]
CLEAN = ("Edit image 1: remove every background person, figure, silhouette and crowd, replacing them with the empty dark "
         "infernal factory that surrounds them (chains, iron machinery, red glow). Keep everything else exactly the same: same "
         "composition, camera, lighting, colors, main subject, pose and hands. Photorealistic, no text.")
REVISE = {"01_line_pour": CLEAN, "03_overseer_arrives": CLEAN, "04_overseer_closeup": CLEAN,
          "05_overseer_snap": CLEAN + " She has exactly two arms.", "09_overseer_disappointed": CLEAN, "13_overseer_pleased": CLEAN}

for n in KEEP_QWEN: shutil.copyfile(os.path.join(QWEN, n + ".png"), os.path.join(OUT, FINAL, n + ".png"))
for n in KEEP_GPT: shutil.copyfile(os.path.join(GPT, n + ".png"), os.path.join(OUT, FINAL, n + ".png"))
for n, p in REVISE.items():
    gen(dict(IMG, seed=11, image_refs=[os.path.join(GPT, n + ".png")], video_prompt_type="I", prompt=p), f"{FINAL}/{n}.png", force=True)
print("MERGE DONE", flush=True)
