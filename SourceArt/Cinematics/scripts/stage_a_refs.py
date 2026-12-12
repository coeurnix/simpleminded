"""Stage A: demon voice reference + keyframe images for the cutscenes."""
from wgp_common import gen, OUT
import os

DEMON_VOICE = ("A woman in her thirties with a low, smoky, velvety alto voice. Purring, amused and "
               "seductive, with an undercurrent of menace. Crisp, elegant American diction, unhurried "
               "pace, dark dry wit, close to the microphone.")
gen({"model_type": "qwen3_tts_voicedesign",
     "prompt": "Well, well. Four hundred and twelve years of pouring water, darling. I almost admire the dedication. Almost.",
     "alt_prompt": DEMON_VOICE, "model_mode": "english", "duration_seconds": 14},
    "audio/demon_voice_ref.wav")

FUD_VOICE = ("A man in his late twenties with a goofy, slow, slightly nasal voice and a mild Southern "
             "drawl. Sweet, dim-witted and cheerful, easily amazed, a bit breathless, like a lovable simpleton.")
gen({"model_type": "qwen3_tts_voicedesign",
     "prompt": "Hello? Who's this? Golly... is this a ghost? Ma always said the phone could ring from the other side!",
     "alt_prompt": FUD_VOICE, "model_mode": "english", "duration_seconds": 14},
    "audio/fud_voice_ref.wav")

# Qwen Image 2.1 Turbo (already installed locally; no downloads).
IMG = {"model_type": "qwen_image_21_turbo_7B", "image_mode": 1, "resolution": "1920x1088",
       "num_inference_steps": 8, "guidance_scale": 1.0, "sample_solver": "qwen21_turbo", "negative_prompt": " ",
       "batch_size": 1, "custom_settings": {"qwen21_kv_cache": "Disabled", "rgba": "Disabled"}}
STYLE = (" Cinematic film still, photorealistic, shot on 35mm with an anamorphic lens, shallow depth of field, "
         "film grain, dramatic chiaroscuro lighting, rich deep reds and amber, no text, no watermark.")

shots = {
 "hell_line": "A first-person point of view looking down at a long industrial assembly line in a vast cavern of Hell. "
   "The viewer's own two pale hands hold a dented tin pitcher, pouring clear water into a plain drinking glass that sits in a "
   "rotating metal holder on a grimy conveyor belt. Rows of identical glasses stretch away on the belt into red haze. "
   "Black iron gantries, hanging chains, rivers of lava glowing far below, sparks and drifting ash, other hunched damned souls in "
   "grey smocks working identical stations far down the line under harsh furnace light.",
 "demon_portrait": "A seductive yet terrifying female demon standing on a catwalk beside an infernal assembly line in Hell, "
   "medium close-up, looking straight into the camera with a knowing smirk. Smooth charcoal-grey skin with faint glowing ember "
   "cracks along her collarbones, large black ram horns curling from sleek black hair pulled into a severe bun, glowing amber "
   "eyes with slit pupils, sharp cheekbones, dark red lips. She wears an immaculate tailored black pinstripe business suit with a "
   "crimson silk shirt, and holds a black leather clipboard. Behind her, conveyor belts, chains and red furnace haze.",
 "cctv_desk": "A first-person point of view of a small cramped security desk in Hell: a bank of six old CRT monitors in a "
   "rusty iron frame, each showing grainy black-and-white security camera footage of the dark interior of a candy factory at "
   "night, and on the desk a large chunky red push-button labeled CALL beside an old beige telephone handset. Red ambient "
   "furnace glow, chains, smoke, ash particles.",
 "factory_exterior": "Exterior of a mid-sized 1980s American candy factory at night, red brick and pastel pink painted "
   "walls, a large faded vintage rooftop sign shaped like a swirl lollipop reading SUGARBELLE CANDY CO., chain-link fence, "
   "locked gate with a padlock, sodium street lights, light fog, wet asphalt parking lot, a black luxury sedan parked in "
   "the shadows.",
 "factory_fire": "Exterior of a mid-sized 1980s American candy factory at night completely engulfed in roaring orange "
   "flames and thick black smoke, the faded swirl lollipop rooftop sign reading SUGARBELLE CANDY CO. burning and sagging, "
   "embers swirling, glowing windows bursting, fire reflecting on the wet asphalt.",
 "sprinklers": "Interior of an industrial candy kitchen at night with giant copper chocolate kettles, a small fire just "
   "starting near a red gasoline can on the floor, while ceiling fire sprinklers burst on and spray dense sheets of water "
   "that extinguish the flames, flashing red fire alarm strobe light, steam and smoke, wet pink and white tiles.",
 "stairway": "A first-person point of view in Hell: the viewer has turned around on an infernal assembly line and sees, "
   "directly behind the workstation, a radiant white marble stairway ascending up through the smoke and red darkness into "
   "brilliant heavenly golden-white light, soft clouds at the top, beams of light cutting through drifting ash.",
}
for name, prompt in shots.items():
    gen(dict(IMG, prompt=prompt + STYLE), f"refs/{name}.png")

fud = os.path.abspath(os.path.join(OUT, "..", "Rocketbox", "Male_Adult_04", "Male_Adult_04.png"))
EDIT = dict(IMG, image_refs=[fud], video_prompt_type="I")
gen(dict(EDIT, prompt="The man in image 1. Show this exact man, same face, afro hair, beard, black leather hooded jacket, "
   "cyan t-shirt, olive pants and sneakers, in a photorealistic night scene: he stands outside a candy factory, wrapped in a grey "
   "emergency blanket, soot on his cheeks, grinning goofily and waving, while firefighters in yellow turnout gear stand beside "
   "him next to a red fire engine with flashing lights, water dripping from the factory doorway behind them." + STYLE),
    "refs/fud_rescued.png")
gen(dict(EDIT, prompt="The man in image 1. Show this exact man, same face, afro hair, beard, black leather hooded jacket, "
   "cyan t-shirt, olive pants and sneakers, asleep and snoring on a worn mustard-yellow couch in a shabby factory employee "
   "break room at night, mouth open, surrounded by dozens of empty candy wrappers, a half-eaten lollipop in his hand, lit by "
   "one flickering fluorescent tube." + STYLE),
    "refs/fud_asleep.png")
print("STAGE A DONE", flush=True)
