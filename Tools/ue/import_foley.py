"""Import the factory sound library and any available mastered Overseer lines."""
import os
import sys
from pathlib import Path
import unreal

sys.path.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "ue"))
from sm_import import SRC, eal, import_files

for folder in ("SFX", "VO"):
    paths = sorted((Path(SRC) / "Audio" / folder).glob("*.wav"))
    if not paths:
        continue
    assets = import_files([str(p) for p in paths], "/Game/Audio/" + folder)
    assert len(paths) == len(assets)
    for path in assets:
        wave = eal.load_asset(path)
        assert isinstance(wave, unreal.SoundWave)
        wave.set_editor_property("looping", wave.get_name() in ("SFX_Ringback", "SFX_HellBooth"))
        assert eal.save_loaded_asset(wave, only_if_is_dirty=False)
        unreal.log("[FactoryAudio] " + path)
