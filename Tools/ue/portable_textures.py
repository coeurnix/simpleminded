"""Keep texture source references portable when moving this project between PCs.
The Interchange node cache can include absolute workstation paths even where
SourceData is relative. Rebuild the editor-only import metadata for loose files.
"""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
eal = unreal.EditorAssetLibrary
for directory in ("/Game/UI", "/Game/Characters/Fud/Textures"):
    for path in eal.list_assets(directory):
        asset = eal.load_asset(path)
        if not isinstance(asset, unreal.Texture2D):
            continue
        old = asset.get_editor_property("asset_import_data")
        if not old:
            continue
        source = Path(old.get_first_filename())
        if not source.is_file() or "SourceArt" not in source.parts:
            continue
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        unreal.SystemLibrary.execute_console_command(world, "SM.PortableTexture " + path)
        if asset.get_editor_property("asset_import_data") == old:
            raise RuntimeError("Source migration failed for " + path)
        eal.save_loaded_asset(asset, only_if_is_dirty=False)
        unreal.log("Portable texture " + asset.get_name())
