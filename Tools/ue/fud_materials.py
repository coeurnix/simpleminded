# Imports Fud's Rocketbox textures and builds simple PBR materials for the skeletal mesh slots.
import sys, os, unreal
sys.path.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "ue"))
from sm_import import eal, PROJ, SRC

mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
out = []
TEX_DIR = os.path.join(SRC, "Rocketbox", "Male_Adult_04", "Textures")
DEST = "/Game/Characters/Fud/Textures"

tasks = []
for f in sorted(os.listdir(TEX_DIR)):
    if f.lower().endswith(".tga"):
        t = unreal.AssetImportTask()
        t.filename = os.path.join(TEX_DIR, f)
        t.destination_path = DEST
        t.automated = True
        t.replace_existing = True
        t.save = True
        tasks.append(t)
tools.import_asset_tasks(tasks)


def tex(name):
    a = unreal.load_asset("%s/%s.%s" % (DEST, name, name))
    if a and name.endswith("_normal"):
        a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        a.set_editor_property("srgb", False)
        eal.save_loaded_asset(a)
    elif a and name.endswith("_specular"):
        a.set_editor_property("srgb", False)
        eal.save_loaded_asset(a)
    return a


def make(slot, masked=False):
    path = "/Game/Characters/Fud/M_Fud_" + slot
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = tools.create_asset("M_Fud_" + slot, "/Game/Characters/Fud", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    col = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -500, -100)
    col.texture = tex("m006_%s_color" % slot)
    mel.connect_material_property(col, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    if masked:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
        mel.connect_material_property(col, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    nt = tex("m006_%s_normal" % slot)
    if nt:
        n = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -500, 200)
        n.texture = nt
        n.sampler_type = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
        mel.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)
    st = tex("m006_%s_specular" % slot)
    if st:
        s = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -800, 450)
        s.texture = st
        s.sampler_type = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
        inv = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -300, 450)
        inv.set_editor_property("const_a", 0.85)
        inv.set_editor_property("const_b", 0.45)
        mel.connect_material_expressions(s, "R", inv, "Alpha")
        mel.connect_material_property(inv, "", unreal.MaterialProperty.MP_ROUGHNESS)
        spec = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 600)
        spec.set_editor_property("r", 0.35)
        mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


mats = {"m006_body": make("body"), "m006_head": make("head"), "m006_opacity": make("opacity", True)}
sk = unreal.load_asset("/Game/Characters/Fud/Male_Adult_04.Male_Adult_04")
sms = list(sk.get_editor_property("materials"))
for i, sm in enumerate(sms):
    slot = str(sm.get_editor_property("material_slot_name"))
    cur = sm.get_editor_property("material_interface")
    cname = cur.get_name() if cur else ""
    for k, m in mats.items():
        if k in slot or k in cname:
            sm.set_editor_property("material_interface", m)
            out.append("slot %d %s -> %s" % (i, slot, m.get_name()))
    sms[i] = sm
sk.set_editor_property("materials", sms)
eal.save_loaded_asset(sk)
open(os.path.join(PROJ, "Saved", "sm_fud_materials.txt"), "w").write("\n".join(out) or "no slots matched")
