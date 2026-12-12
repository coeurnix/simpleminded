# Copyright (c) 2026 Coeurnix. MIT License.
# Editor-side import helpers for Simpleminded. Run with:
#   UnrealEditor-Cmd.exe Simpleminded.uproject -ExecutePythonScript="Tools/ue/<script>.py" -unattended -nosplash
import os, json, glob
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJ, "SourceArt")
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(*a):
    unreal.log("[SM] " + " ".join(str(x) for x in a))


def use_legacy_fbx(enable=True):
    # Legacy FBX importer gives us FbxImportUI control over skeleton/animation import.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX " + ("false" if enable else "true"))


def import_files(files, dest, options=None, replace=True):
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.filename = f
        t.destination_path = dest
        t.automated = True
        t.save = True
        t.replace_existing = replace
        if options is not None:
            t.options = options
        tasks.append(t)
    asset_tools.import_asset_tasks(tasks)
    out = []
    for t in tasks:
        out += list(t.imported_object_paths or [])
    return out


def import_character():
    use_legacy_fbx(True)
    base = os.path.join(SRC, "Rocketbox", "Male_Adult_04")
    opts = unreal.FbxImportUI()
    opts.set_editor_property('import_mesh', True)
    opts.set_editor_property('import_as_skeletal', True)
    opts.set_editor_property('import_animations', False)
    opts.set_editor_property('import_materials', True)
    opts.set_editor_property('import_textures', True)
    opts.set_editor_property('create_physics_asset', True)
    opts.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    sk = opts.skeletal_mesh_import_data
    sk.set_editor_property('convert_scene', True)
    sk.set_editor_property('convert_scene_unit', True)
    paths = import_files([os.path.join(base, "Male_Adult_04.fbx")], "/Game/Characters/Fud", opts)
    eal.save_directory("/Game/Characters/Fud", only_if_is_dirty=False, recursive=False)
    log("character:", paths)
    return paths


def find_asset(folder, cls):
    for p in eal.list_assets(folder, recursive=False, include_folder=False):
        a = eal.load_asset(p)
        if isinstance(a, cls):
            return a
    return None


def import_anims(names=None):
    use_legacy_fbx(True)
    skel = find_asset("/Game/Characters/Fud", unreal.Skeleton)
    if not skel:
        raise RuntimeError("Fud skeleton missing; import the character first")
    files = sorted(glob.glob(os.path.join(SRC, "Rocketbox", "Animations", "*.fbx")))
    if names:
        files = [f for f in files if os.path.splitext(os.path.basename(f))[0] in names]
    opts = unreal.FbxImportUI()
    opts.set_editor_property('import_mesh', False)
    opts.set_editor_property('import_as_skeletal', True)
    opts.set_editor_property('import_animations', True)
    opts.set_editor_property('import_materials', False)
    opts.set_editor_property('import_textures', False)
    opts.set_editor_property('skeleton', skel)
    opts.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_ANIMATION)
    ad = opts.anim_sequence_import_data
    ad.set_editor_property('convert_scene', True)
    ad.set_editor_property('convert_scene_unit', True)
    ad.set_editor_property('import_bone_tracks', True)
    ad.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    paths = import_files(files, "/Game/Characters/Fud/Anims", opts)
    # Rename "<file>_<take>" to "<file>" so code can find them.
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        for p in eal.list_assets("/Game/Characters/Fud/Anims", recursive=False):
            an = p.split(".")[-1]
            if an.startswith(name) and an != name and isinstance(eal.load_asset(p), unreal.AnimSequence):
                if not eal.does_asset_exist("/Game/Characters/Fud/Anims/" + name):
                    eal.rename_asset(p, "/Game/Characters/Fud/Anims/" + name)
    eal.save_directory("/Game/Characters/Fud", only_if_is_dirty=False, recursive=True)
    log("anims:", len(paths))
    return paths


def glb_pipeline(combine=True):
    src = unreal.load_asset("/Interchange/Pipelines/DefaultAssetsPipeline")
    pipe = unreal.InterchangeGenericAssetsPipeline()
    if eal.does_asset_exist("/Game/_Tmp/SMGlbPipeline"):
        pipe = unreal.load_asset("/Game/_Tmp/SMGlbPipeline")
    elif src:
        # copy defaults
        pipe = unreal.EditorAssetLibrary.duplicate_loaded_asset(src, "/Game/_Tmp/SMGlbPipeline") or pipe
    mp = pipe.get_editor_property("mesh_pipeline")
    mp.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.ALL if combine else unreal.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
    mp.set_editor_property("import_static_meshes", True)
    mp.set_editor_property("import_skeletal_meshes", False)
    mp.set_editor_property("collision", True)
    mp.set_editor_property("build_nanite", False)
    cd = pipe.get_editor_property("common_meshes_properties")
    cd.set_editor_property("force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_STATIC_MESH)
    return pipe


def import_glb(path, dest, combine=True):
    mgr = unreal.InterchangeManager.get_interchange_manager_scripted()
    sd = unreal.InterchangeManager.create_source_data(path)
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.replace_existing = True
    params.override_pipelines.append(unreal.SoftObjectPath(glb_pipeline(combine).get_path_name()))
    mgr.import_asset(dest, sd, params)
    eal.save_directory(dest, only_if_is_dirty=False, recursive=True)
    name = os.path.splitext(os.path.basename(path))[0]
    sm = None
    for p in eal.list_assets(dest, recursive=False):
        a = eal.load_asset(p)
        if isinstance(a, unreal.StaticMesh) and (p.split(".")[-1] == name or sm is None):
            sm = a
    return sm


def bounds_cm(sm):
    b = sm.get_bounding_box()
    return (b.min.x, b.min.y, b.min.z), (b.max.x, b.max.y, b.max.z)
