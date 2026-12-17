"""共通の材質と、傷や汚れの元になる絵を作る。art build Shared/surface で実行。中身の計算は同じフォルダの .hlsl。"""
import os
import random
import struct
import zlib
import unreal as u

HERE = os.path.dirname(os.path.abspath(__file__))
SIZE = 1024
at = u.MaterialProperty
Edit = u.MaterialEditingLibrary
FLOAT1, FLOAT3 = u.CustomMaterialOutputType.CMOT_FLOAT1, u.CustomMaterialOutputType.CMOT_FLOAT3


def noise(seed, cells, octaves):
    """端がつながる、むらの絵 (0〜1)。"""
    rng, total, weight = random.Random(seed), [0.0] * (SIZE * SIZE), 0.0
    for octave in range(octaves):
        n, gain = cells << octave, 0.5 ** octave
        if n > SIZE:
            break
        grid = [[rng.random() for _ in range(n)] for _ in range(n)]
        step = SIZE // n
        ease = [(t := i / step) * t * (3 - 2 * t) for i in range(step)]
        weight += gain
        for gy in range(n):
            top, low = grid[gy], grid[(gy + 1) % n]
            for sy in range(step):
                v = ease[sy]
                edge = [top[x] + (low[x] - top[x]) * v for x in range(n)]
                i = (gy * step + sy) * SIZE
                for x in range(n):
                    a, b = edge[x], edge[(x + 1) % n]
                    for s in ease:
                        total[i] += (a + (b - a) * s) * gain
                        i += 1
    low, high = min(total), max(total)
    return [(v - low) / (high - low) for v in total]


def scratches(seed):
    rng, out = random.Random(seed), [0.0] * (SIZE * SIZE)
    for _ in range(420):
        x, y, way, power = rng.random() * SIZE, rng.random() * SIZE, rng.gauss(0.5, 0.5), rng.random() ** 2
        dx, dy = 1.0, way * 0.4
        for i in range(int(rng.random() ** 2 * 260) + 12):
            spot = (int(y + dy * i) % SIZE) * SIZE + int(x + dx * i) % SIZE
            out[spot] = max(out[spot], power)
    return out


def write_png(path, channels):
    rows = bytearray()
    for y in range(SIZE):
        rows.append(0)
        for x in range(y * SIZE, (y + 1) * SIZE):
            rows += bytes(int(c[x] * 255) for c in channels)
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    with open(path, "wb") as file:
        file.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))


def detail_texture(tools, library):
    path = os.path.join(HERE, "detail.png")
    if not os.path.exists(path):
        write_png(path, (noise(1, 4, 8), scratches(2), noise(3, 32, 5)))
    task = u.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = path, "/Game/Art/Shared", "T_Detail"
    task.automated, task.replace_existing, task.save = True, True, False
    tools.import_asset_tasks([task])
    texture = library.load_asset("/Game/Art/Shared/T_Detail")
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
    library.save_loaded_asset(texture, False)
    return texture


def make(name, kit, code, inputs, outputs, result=at.MP_BASE_COLOR, setup=None):
    """1つの HLSL の箱に、入口と出口をつないだだけの材質を作る。"""
    tools, library, texture = kit
    path = f"/Game/Art/Shared/{name}"
    if library.does_asset_exist(path):
        material = library.load_asset(path)
        Edit.delete_all_material_expressions(material)
    else:
        material = tools.create_asset(name, "/Game/Art/Shared", u.Material, u.MaterialFactoryNew())
    if setup:
        setup(material)
    box = Edit.create_material_expression(material, u.MaterialExpressionCustom, -300, 0)
    with open(os.path.join(HERE, code), encoding="utf-8") as file:
        box.set_editor_property("code", file.read())
    box.set_editor_property("output_type", FLOAT3)
    box.set_editor_property("description", code)
    pins, extra = [], []
    for pin in inputs:
        item = u.CustomInput()
        item.set_editor_property("input_name", pin)
        pins.append(item)
    for pin, kind, _ in outputs:
        item = u.CustomOutput()
        item.set_editor_property("output_name", pin)
        item.set_editor_property("output_type", kind)
        extra.append(item)
    box.set_editor_property("inputs", pins)
    box.set_editor_property("additional_outputs", extra)
    for row, (pin, source) in enumerate(inputs.items()):
        node, out = None, ""
        if isinstance(source, tuple) and source[0] == "node":
            node = Edit.create_material_expression(material, source[1], -900, row * 120)
            out = source[2] if len(source) > 2 else ""
        elif pin == "Tex":
            node = Edit.create_material_expression(material, u.MaterialExpressionTextureObjectParameter, -900, row * 120)
            node.set_editor_property("parameter_name", "Detail")
            node.set_editor_property("texture", texture)
            node.set_editor_property("sampler_type", u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        else:
            kind = u.MaterialExpressionVectorParameter if isinstance(source, tuple) else u.MaterialExpressionScalarParameter
            node = Edit.create_material_expression(material, kind, -900, row * 120)
            node.set_editor_property("parameter_name", pin)
            if pin == "Hit":
                # 体ごとに C++ から渡す値 (URiotFigure)。番号は 0
                node.set_editor_property("use_custom_primitive_data", True)
                node.set_editor_property("primitive_data_index", 0)
            if pin == "Aura":
                # 技の効果と、置いた物に当たったときの光。番号は 1〜3
                node.set_editor_property("use_custom_primitive_data", True)
                node.set_editor_property("primitive_data_index", 1)
            node.set_editor_property("default_value", u.LinearColor(*source) if isinstance(source, tuple) else source)
        if pin == "P":
            # cm を m にする
            scale = Edit.create_material_expression(material, u.MaterialExpressionMultiply, -600, row * 120)
            scale.set_editor_property("const_b", 0.01)
            Edit.connect_material_expressions(node, out, scale, "A")
            node, out = scale, ""
        if not Edit.connect_material_expressions(node, out, box, pin):
            raise RuntimeError(f"{name}: {pin} をつなげない")
    for pin, _, target in [("return", None, result), *outputs]:
        if not Edit.connect_material_property(box, pin, target) and not (pin == "return" and Edit.connect_material_property(box, "", target)):
            raise RuntimeError(f"{name}: {pin} を出せない")
    Edit.recompile_material(material)
    library.save_loaded_asset(material, False)


def flags(*names, **values):
    def apply(material):
        for name in names:
            material.set_editor_property(name, True)
        for name, value in values.items():
            material.set_editor_property(name, value)
    return apply


def build(tools, library):
    kit = (tools, library, detail_texture(tools, library))
    position, normal = ("node", u.MaterialExpressionWorldPosition), ("node", u.MaterialExpressionVertexNormalWS)
    view, clock = ("node", u.MaterialExpressionCameraVectorWS), ("node", u.MaterialExpressionTime)
    common = [("Metal", FLOAT1, at.MP_METALLIC), ("Rough", FLOAT1, at.MP_ROUGHNESS), ("Light", FLOAT3, at.MP_EMISSIVE_COLOR), ("Bumped", FLOAT3, at.MP_NORMAL)]
    make("M_Surface", kit, "Surface.hlsl", {
        "Tex": None, "UV": ("node", u.MaterialExpressionTextureCoordinate), "VColor": ("node", u.MaterialExpressionVertexColor), "N": normal, "View": view,
        "Color": (1, 1, 1, 1), "WearColor": (0.5, 0.5, 0.52, 1), "RimColor": (0.35, 0.8, 1.0, 1),
        "Metallic": 0.0, "Roughness": 0.5, "Glow": 0.0, "Wear": 0.0, "WearMetal": 1.0, "Grime": 0.0, "Bump": 0.6, "Tiling": 1.0, "Rim": 0.0, "Hit": 0.0, "Aura": (0, 0, 0, 1),
    }, common, setup=flags("used_with_skeletal_mesh", "used_with_instanced_static_meshes", "used_with_nanite"))
    world = {"Tex": None, "P": position, "N": normal}
    tint = {"Color": (0.05, 0.045, 0.07, 1), "Color2": (0.09, 0.08, 0.12, 1)}
    solid = flags("used_with_instanced_static_meshes", tangent_space_normal=False)
    make("M_Wall", kit, "Wall.hlsl", {**world, "View": ("node", u.MaterialExpressionPixelDepth), **tint, "Pattern": 0.0, "Wet": 0.6, "Glow": 3.0}, common, setup=solid)
    make("M_Ground", kit, "Ground.hlsl", {**world, **tint, "Puddles": 0.46, "Time": clock}, common, setup=solid)
    def rain(material):
        flags("used_with_instanced_static_meshes", "two_sided", blend_mode=u.BlendMode.BLEND_TRANSLUCENT, shading_model=u.MaterialShadingModel.MSM_UNLIT)(material)
        for kind, name, value, target in ((u.MaterialExpressionVectorParameter, "Color", u.LinearColor(0.25, 0.32, 0.42, 1), at.MP_EMISSIVE_COLOR), (u.MaterialExpressionScalarParameter, "Opacity", 0.16, at.MP_OPACITY)):
            node = Edit.create_material_expression(material, kind, -300, 400)
            node.set_editor_property("parameter_name", name)
            node.set_editor_property("default_value", value)
            Edit.connect_material_property(node, "", target)
    make("M_Rain", kit, "RainFall.hlsl", {"Origin": ("node", u.MaterialExpressionObjectPositionWS), "Camera": ("node", u.MaterialExpressionCameraPositionWS), "Time": clock, "Speed": 1100.0}, [], result=at.MP_WORLD_POSITION_OFFSET, setup=rain)
    u.log("RiotPython: 共通の材質 4、絵 1 を保存した")
