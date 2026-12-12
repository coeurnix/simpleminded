import sys, os, unreal
sys.path.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "ue"))
import importlib, sm_import
importlib.reload(sm_import)
from sm_import import *

out = []
try:
    import_character()
    sk = find_asset("/Game/Characters/Fud", unreal.SkeletalMesh)
    b = sk.get_bounds()
    out.append("skeletal bounds origin %s extent %s" % (b.origin, b.box_extent))
    skel = find_asset("/Game/Characters/Fud", unreal.Skeleton)
    names = [str(skel.get_bone_name(i)) if hasattr(skel, "get_bone_name") else "" for i in range(0)]
    import_anims(["m_idle_neutral_01", "m_walk_funny_01"])
    out.append("anims: " + ", ".join(eal.list_assets("/Game/Characters/Fud/Anims")))
    door = import_glb(os.path.join(SRC, "Env", "Stage1_BreakRoom", "export", "SM_Door_Industrial.glb"), "/Game/Env/Test")
    out.append("door bounds %s" % (bounds_cm(door),))
    room = import_glb(os.path.join(SRC, "Env", "Stage1_BreakRoom", "export", "SM_BreakRoom.glb"), "/Game/Env/Test")
    out.append("room bounds %s" % (bounds_cm(room),))
    out.append("assets: " + ", ".join(eal.list_assets("/Game/Env/Test")))
except Exception as e:
    import traceback
    out.append("ERROR " + traceback.format_exc())
open(os.path.join(PROJ, "Saved", "sm_test_import.txt"), "w").write("\n".join(out))
