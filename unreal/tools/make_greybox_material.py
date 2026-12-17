"""仮のマップに貼る材質 /Game/Greybox/M_Greybox を作り直す。1 m ごとの線と市松模様を、世界の座標で描く。
実行: unreal/tools/dev.ps1 python unreal/tools/make_greybox_material.py
"""
import unreal

FOLDER, NAME = "/Game/Greybox", "M_Greybox"
CODE = """
float3 p = P / 100.0;
float3 side = step(abs(N), 0.7);
float3 gap = abs(frac(p + 0.5) - 0.5);
float3 lines = (1.0 - smoothstep(0.01, 0.02, gap)) * side;
float3 cell = floor(p + 0.001) * side;
float checker = frac(dot(cell, 1.0) * 0.5) * 2.0;
float shade = (N.z > 0.7 ? 0.30 : 0.42) * lerp(0.88, 1.0, checker);
return lerp(shade, 0.08, saturate(lines.x + lines.y + lines.z)).xxx;
"""

if unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/{NAME}"):
    unreal.EditorAssetLibrary.delete_asset(f"{FOLDER}/{NAME}")
material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
material.set_editor_property("used_with_instanced_static_meshes", True)
edit = unreal.MaterialEditingLibrary
custom = edit.create_material_expression(material, unreal.MaterialExpressionCustom, -400, 0)
custom.set_editor_property("code", CODE)
custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
inputs = []
for name in ("P", "N"):
    item = unreal.CustomInput()
    item.set_editor_property("input_name", name)
    inputs.append(item)
custom.set_editor_property("inputs", inputs)
position = edit.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -700, -100)
normal = edit.create_material_expression(material, unreal.MaterialExpressionVertexNormalWS, -700, 100)
rough = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 250)
rough.set_editor_property("r", 0.9)
ok = [
    edit.connect_material_expressions(position, "", custom, "P"),
    edit.connect_material_expressions(normal, "", custom, "N"),
    edit.connect_material_property(custom, "", unreal.MaterialProperty.MP_BASE_COLOR),
    edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS),
]
if not all(ok):
    raise RuntimeError(f"つなげない: {ok}")
edit.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)
unreal.log("RiotPython: 保存した")
