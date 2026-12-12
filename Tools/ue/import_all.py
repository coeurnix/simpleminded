# Imports every source asset into /Game. Safe to re-run.
import sys, os, glob, unreal
sys.path.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "ue"))
import importlib, sm_import
importlib.reload(sm_import)
from sm_import import *

report = []
try:
    if os.environ.get("SM_IMPORT_CHAR"):
        import_character()
        import_anims()
    report.append("anims: %d" % len(eal.list_assets("/Game/Characters/Fud/Anims")))

    if eal.does_directory_exist("/Game/Env/Test"):
        eal.delete_directory("/Game/Env/Test")
    for stage_dir in sorted(glob.glob(os.path.join(SRC, "Env", "Stage*"))):
        stage = os.path.basename(stage_dir)
        only = os.environ.get("SM_ONLY_STAGE")
        if only and stage not in only.split(","):
            continue
        for g in sorted(glob.glob(os.path.join(stage_dir, "export_pot", "*.glb"))):
            targets = os.environ.get("SM_ONLY_MESH")
            if targets and os.path.splitext(os.path.basename(g))[0] not in targets.split(","):
                continue
            dest = "/Game/Env/%s/%s" % (stage, os.path.splitext(os.path.basename(g))[0])
            sm = import_glb(g, dest)
            if sm:
                # Rooms: per-poly collision so the navmesh follows the real floor/walls.
                if "Room" in sm.get_name() or "Floor" in sm.get_name() or "Dressing" in sm.get_name():
                    bs = sm.get_editor_property("body_setup")
                    if bs:
                        bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                    eal.save_loaded_asset(sm)
                report.append("%s %s" % (sm.get_path_name(), bounds_cm(sm)))
            else:
                report.append("FAILED " + g)

    # UI textures (if present).
    ui = []
    for f in ["T_TryllLogo.png", "T_MenuBackground.png", "T_LeftGradient.png"]:
        p = os.path.join(SRC, "UI", f)
        if os.path.exists(p):
            ui.append(p)
    if ui and not os.environ.get("SM_ONLY_MESH"):
        for p in import_files(ui, "/Game/UI"):
            t = eal.load_asset(p)
            if isinstance(t, unreal.Texture2D):
                t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
                t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
                t.set_editor_property("never_stream", True)
                eal.save_loaded_asset(t)
        report.append("ui: %d" % len(ui))
except Exception:
    import traceback
    report.append("ERROR " + traceback.format_exc())
open(os.path.join(PROJ, "Saved", "sm_import_all.txt"), "w").write("\n".join(report))
