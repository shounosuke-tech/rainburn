"""仮の銃の材質と、音の取り込み。Godot 版の wav (自作) を /Game/Audio へ入れる。
実行: unreal/tools/dev.ps1 python unreal/tools/make_weapon_assets.py
"""
import glob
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
        material.set_editor_property("used_with_instanced_static_meshes", True)
    if not edit.connect_material_property(color, "", target):
        raise RuntimeError(f"{name}: つなげない")
    edit.recompile_material(material)
    library.save_loaded_asset(material)


make_material("M_Flat", False)
make_material("M_Glow", True)

project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
source = os.path.abspath(os.path.join(project, "..", "assets", "sounds"))
files = {os.path.splitext(os.path.basename(p))[0]: p for p in glob.glob(os.path.join(source, "guns", "*.wav"))}
# 技の音。防壁の音は、弾が壁に当たる音 (wall) と名前がぶつかるので替える。
for path in glob.glob(os.path.join(source, "abilities", "*.wav")):
    name = os.path.splitext(os.path.basename(path))[0]
    files["barrier" if name == "wall" else name] = path
for name in ("hit", "headshot", "down", "wall", "empty", "reload_start", "reload_end", "player_hurt"):
    files[name] = os.path.join(source, f"placeholder_{name}.wav")
for name, path in files.items():
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = "/Game/Audio"
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    tools.import_asset_tasks([task])
    sound = library.load_asset(f"/Game/Audio/{name}")
    if not isinstance(sound, unreal.SoundWave):
        raise RuntimeError(f"{name}: 取り込めない")
    sound.set_editor_property("looping", name == "spin_loop")
    library.save_loaded_asset(sound)
unreal.log(f"RiotPython: 材質 2、音 {len(files)} を保存した")
