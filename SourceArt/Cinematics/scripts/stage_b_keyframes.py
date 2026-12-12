"""Stage B: cutscene keyframes with Qwen Image 2.1 Turbo (local). Clean, single-subject frames.
Rules: only the named characters appear (no crowds/background people); uncluttered compositions;
first-person shots never show the hero except their own hands."""
import os
from wgp_common import gen, OUT

IMG = {"model_type": "qwen_image_21_turbo_7B", "image_mode": 1, "resolution": "1920x1088",
       "num_inference_steps": 8, "guidance_scale": 1.0, "sample_solver": "qwen21_turbo", "negative_prompt": " ",
       "batch_size": 1, "custom_settings": {"qwen21_kv_cache": "Disabled", "rgba": "Disabled"}}
STYLE = (" Cinematic film still, photorealistic, 35mm anamorphic lens, shallow depth of field, subtle film grain, "
         "dramatic low-key lighting, simple clean uncluttered composition with negative space, a single clear subject, "
         "no other people, no crowd, no background figures, no text, no watermark.")
HELL = " Setting: a dark infernal factory, black iron and chains, deep red furnace glow and drifting embers, mostly dark empty space."

DEMON = os.path.join(OUT, "refs", "demon_portrait.png")
FUD = os.path.join(OUT, "refs", "fud_asleep.png")
D = "The woman in image 1, exactly the same face, charcoal-grey skin, black ram horns, amber eyes, black pinstripe suit with crimson shirt. "
F = "The man in image 1, exactly the same face, afro hair, short beard, black hooded jacket, cyan t-shirt, olive pants. "

def demon(p): return dict(IMG, image_refs=[DEMON], video_prompt_type="I", prompt=D + p + HELL + STYLE)
def fud(p):   return dict(IMG, image_refs=[FUD], video_prompt_type="I", prompt=F + p + STYLE)
def plain(p, hell=True): return dict(IMG, prompt=p + (HELL if hell else "") + STYLE)

FP = "First-person point of view; only the viewer's own two pale hands are visible, no other body parts. "
SHOTS = {
 "01_line_pour": plain(FP + "The hands hold a dented tin pitcher and pour clear water into a single plain drinking glass standing in a "
   "metal holder on a short dark conveyor belt. Close framing on the glass and the pouring water."),
 "02_line_empty": plain(FP + "The hands tip a full drinking glass over a black iron drain grate, the water splashing away into the dark. "
   "The empty conveyor belt continues behind it."),
 "03_overseer_arrives": demon("She walks toward the camera along a narrow black iron catwalk, full body, confident stride, holding a "
   "black leather clipboard, backlit by red furnace glow."),
 "04_overseer_closeup": demon("Close-up portrait, she leans toward the camera with a knowing, seductive smirk, eyes glowing."),
 "05_overseer_snap": demon("Medium shot, she raises one hand and snaps her fingers; a burst of orange sparks flies from her fingertips, "
   "her other hand holds the clipboard."),
 "06_cctv_booth": plain(FP + "A small dark security desk: a bank of four old CRT monitors showing grainy black-and-white night "
   "security footage of an empty candy factory, a chunky red push-button and an old beige telephone handset on the desk."),
 "07_grubb_gascan": plain("Inside a dark 1980s candy factory office at night, a heavyset middle-aged man in an expensive camel coat, seen "
   "from behind and in silhouette, pours gasoline from a red jerry can onto the floor. Only this one man.", hell=False),
 "08_factory_burning": plain("Exterior of a small 1980s American candy factory at night, red brick and pastel pink walls, a faded swirl "
   "lollipop rooftop sign, completely engulfed in roaring orange flames and black smoke, wet empty parking lot. No people.", hell=False),
 "09_overseer_disappointed": demon("Medium close-up, she looks down at the camera with cold disappointment, slowly shaking her head, "
   "writing on her clipboard."),
 "10_fire_starts": plain("Close-up of the floor of a dark candy factory kitchen at night: a small fire catches near a red gasoline can, "
   "flames licking pink and white floor tiles. No people.", hell=False),
 "11_sprinklers": plain("Interior of a dark candy factory kitchen with large copper kettles: ceiling fire sprinklers burst on and spray "
   "dense sheets of water that extinguish a small fire on the tiled floor, red alarm strobe light, steam. No people.", hell=False),
 "12_fud_rescued": fud("Outside a candy factory at night, he is wrapped in a grey emergency blanket, soot on his cheeks, grinning goofily "
   "and waving at the camera, one firefighter in yellow turnout gear beside him, a red fire engine's flashing lights behind them. "
   "Exactly two people."),
 "13_overseer_pleased": demon("Medium shot, she smiles with genuine, slightly surprised approval and gives three slow claps, "
   "the clipboard tucked under her arm."),
 "14_stairway": plain("First-person point of view, no body visible: behind a dark iron workstation, a radiant white marble stairway "
   "rises through the red darkness into brilliant golden-white heavenly light and soft clouds. No people, nobody on the stairs."),
 "15_ascend": plain("First-person point of view looking straight up a radiant white marble stairway, the steps glowing, everything "
   "dissolving into blinding warm white light at the top. No people, no body visible.", hell=False),
 "16_menu_background": plain("A small dark security desk in Hell seen from the side: a bank of old CRT monitors glowing with grainy "
   "black-and-white security footage of an empty candy factory and an old beige telephone. All of the subject sits on the right "
   "third of the frame; the left half is almost pure black empty shadow."),
}
for name, s in SHOTS.items():
    gen(s, f"keyframes_qwen/{name}.png", force=True)
print("STAGE B DONE", flush=True)
