"""仮の銃と体の材質 (/Game/Greybox の M_Flat、M_Glow) と、太い光の筋の材質 (M_Beam) を作る。
/Game/Audio の仮の音は、以前ここで Godot 版の wav から取り込んだ物。今は unreal/Art/Audio の音が鳴る。
実行: unreal/tools/dev.ps1 python unreal/tools/make_weapon_assets.py
"""
import os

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


def make_beam():
    """太い光の筋。重ねると明るくなり、縁へ向かって薄くなる。円柱のふたは描かない (筋の継ぎ目に円が見える)。"""
    path = "/Game/Greybox/M_Beam"
    if library.does_asset_exist(path):
        library.delete_asset(path)
    material = tools.create_asset("M_Beam", "/Game/Greybox", unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    color = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    normal = edit.create_material_expression(material, unreal.MaterialExpressionVertexNormalWS, -700, 200)
    eye = edit.create_material_expression(material, unreal.MaterialExpressionCameraVectorWS, -700, 300)
    axis = edit.create_material_expression(material, unreal.MaterialExpressionTransform, -700, 400)
    axis.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    axis.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    up = edit.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -900, 400)
    up.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 0))
    code = edit.create_material_expression(material, unreal.MaterialExpressionCustom, -350, 100)
    code.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    code.set_editor_property("code", """float3 n = normalize(Normal), a = normalize(Axis);
float side = 1 - step(0.9, abs(dot(n, a)));
// 筋に沿って見ても暗くならないよう、見る向きから筋の向きの成分を除いて、縁を求める。
float3 e = Eye - a * dot(Eye, a);
float middle = saturate(dot(n, e / max(length(e), 0.0001)));
return Color * side * (0.15 + 0.85 * middle * middle);""")
    inputs = []
    for name in ("Color", "Normal", "Eye", "Axis"):
        item = unreal.CustomInput()
        item.set_editor_property("input_name", name)
        inputs.append(item)
    code.set_editor_property("inputs", inputs)
    links = [(up, axis, ""), (color, code, "Color"), (normal, code, "Normal"), (eye, code, "Eye"), (axis, code, "Axis")]
    if not all(edit.connect_material_expressions(a, "", b, name) for a, b, name in links) or not edit.connect_material_property(code, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("M_Beam: つなげない")
    edit.recompile_material(material)
    library.save_loaded_asset(material)


# 環境変数 RIOT_MATERIALS=M_Beam のように名前を書けば、その材質だけを作る。
wanted = os.environ.get("RIOT_MATERIALS", "M_Flat,M_Glow,M_Beam").split(",")
for name in wanted:
    if name == "M_Beam":
        make_beam()
    else:
        make_material(name, name == "M_Glow")

unreal.log(f"RiotPython: 材質 {len(wanted)} を保存した")
