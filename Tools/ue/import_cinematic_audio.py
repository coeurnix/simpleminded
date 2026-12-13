"""Import the cinematics' mixed soundtracks (score, Foley and voices) for the web-view cinematics.

Sources: SourceArt/Audio/Cinematics/<Name>_Mix.wav  ->  /Game/Audio/Cinematics/<Name>_Mix
The game plays the mix and starts the page (Content/Cinematics/<Name>/index.html) together.
"""
import os
import sys
import unreal

sys.path.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "ue"))
from sm_import import SRC, eal, import_files

folder = os.path.join(SRC, "Audio", "Cinematics")
files = sorted(os.path.join(folder, f) for f in os.listdir(folder) if f.endswith("_Mix.wav"))
assets = import_files(files, "/Game/Audio/Cinematics")
for path in assets:
    wave = eal.load_asset(path)
    assert isinstance(wave, unreal.SoundWave), path
    wave.set_editor_property("looping", False)
    assert eal.save_loaded_asset(wave, only_if_is_dirty=False), path
    unreal.log("[Cinematic audio] %s %.1fs" % (path, wave.get_editor_property("duration")))
