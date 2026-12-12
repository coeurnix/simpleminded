"""Import the mastered cues and persist loop flags on the three continuous tracks."""
import os
import sys
import unreal

sys.path.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "ue"))
from sm_import import SRC, eal, import_files

loops = {"MUS_Menu", "MUS_Level_Calm", "MUS_Level_Urgent"}
cues = loops | {"MUS_Intro", "MUS_Win", "MUS_Lose", "STG_CallConnected", "STG_StageClear",
                "STG_TimeWarning", "STG_Wrong"}
files = [os.path.join(SRC, "Audio", "Music", name + ".wav") for name in sorted(cues)]
assert all(os.path.isfile(f) for f in files)
assets = import_files(files, "/Game/Audio/Music")
assert len(assets) == len(cues), assets
for path in assets:
    wave = eal.load_asset(path)
    assert isinstance(wave, unreal.SoundWave), path
    wave.set_editor_property("looping", wave.get_name() in loops)
    assert eal.save_loaded_asset(wave, only_if_is_dirty=False), path
    unreal.log("[Music] %s looping=%s" % (path, wave.get_editor_property("looping")))
