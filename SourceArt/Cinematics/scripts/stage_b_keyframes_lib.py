"""Stage B: cutscene keyframes with Qwen Image 2.1 Turbo (local). Clean, single-subject frames.
Rules: only the named characters appear (no crowds/background people); uncluttered compositions;
first-person shots never show the hero except their own hands."""
import os
from wgp_common import OUT

IMG = {"model_type": "qwen_image_21_turbo_7B", "image_mode": 1, "resolution": "1920x1088",
       "num_inference_steps": 8, "guidance_scale": 1.0, "sample_solver": "qwen21_turbo", "negative_prompt": " ",
       "batch_size": 1, "custom_settings": {"qwen21_kv_cache": "Disabled", "rgba": "Disabled"}}
STYLE = (" Cinematic film still, photorealistic, 35mm anamorphic lens, shallow depth of field, subtle film grain, "
         "dramatic low-key lighting, simple clean uncluttered composition with negative space, a single clear subject, "
         "no other people, no crowd, no background figures, no text, no watermark.")
HELL = " Setting: a dark infernal factory, black iron and chains, deep red furnace glow and drifting embers, mostly dark empty space."

