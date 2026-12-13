"""Create /Game/Materials/M_Silhouette: a flat near-black material for Mr. Grubb's figure (skeletal mesh)."""
import unreal
path, name = "/Game/Materials", "M_Silhouette"
if unreal.EditorAssetLibrary.does_asset_exist(path + "/" + name):
    unreal.EditorAssetLibrary.delete_asset(path + "/" + name)
tools = unreal.AssetToolsHelpers.get_asset_tools()
m = tools.create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())
lib = unreal.MaterialEditingLibrary
c = lib.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 0)
c.set_editor_property("constant", unreal.LinearColor(0.008, 0.007, 0.009, 1))
lib.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
r = lib.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 200)
r.set_editor_property("r", 1.0)
lib.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
s = lib.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 300)
s.set_editor_property("r", 0.0)
lib.connect_material_property(s, "", unreal.MaterialProperty.MP_SPECULAR)
m.set_editor_property("used_with_skeletal_mesh", True)
lib.recompile_material(m)
unreal.EditorAssetLibrary.save_loaded_asset(m)
unreal.log("SM_SILHOUETTE ok")
