"""仮の銃と体の材質 (/Game/Greybox の M_Flat と M_Glow) を作る。
/Game/Audio の仮の音は、以前ここで Godot 版の wav から取り込んだ物。今は unreal/Art/Audio の音が鳴る。
実行: unreal/tools/dev.ps1 python unreal/tools/make_weapon_assets.py
"""
import unreal

edit = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.EditorAssetLibrary


def make_material(name, glow):
    path = f"/Game/Greybox/{name}"
    if library.does_asset_exist(path):
        library.delete_asset(path)
    material = tools.create_asset(name, "/Game/Greybox", unreal.Material, unreal.MaterialFactoryNew())
    color = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    target = unreal.MaterialProperty.MP_BASE_COLOR
    if glow:
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        target = unreal.MaterialProperty.MP_EMISSIVE_COLOR
    # 床の輪、煙、炎の縁は、同じ形を並べて描く。
    material.set_editor_property("used_with_instanced_static_meshes", True)
    if not edit.connect_material_property(color, "", target):
        raise RuntimeError(f"{name}: つなげない")
    edit.recompile_material(material)
    library.save_loaded_asset(material)


make_material("M_Flat", False)
make_material("M_Glow", True)

unreal.log("RiotPython: 材質 2 を保存した")
