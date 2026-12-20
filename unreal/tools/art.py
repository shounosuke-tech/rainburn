"""素材を1つ組み立てる。unreal/tools/dev.ps1 art build <種類>/<名前> から呼ぶ。
元は unreal/Art/<種類>/<名前>/、出来上がりは /Game/Art/<種類>/<名前>/。決まりは unreal/Art/contracts.json。
検査は C++ の自動テスト Riot.Art (dev.ps1 art check)、撮影は ARiotArtStage (dev.ps1 art shot)。
"""
import glob
import hashlib
import importlib.util
import json
import math
import os
import sys
import unreal as u

PROJECT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
ART = os.path.join(PROJECT, "Art")
# build.py から、共通の部品 (art_people など) を import できるようにする。
sys.path.insert(0, os.path.join(PROJECT, "tools"))
sys.dont_write_bytecode = True
Library = u.EditorAssetLibrary
Tools = u.AssetToolsHelpers.get_asset_tools()
Edit = u.MaterialEditingLibrary
Mesh = u.GeometryScript_Primitives
MESH_FILES = (".glb", ".fbx")


def fail(text):
    raise RuntimeError(text)


def read(*path):
    with open(os.path.join(ART, *path), encoding="utf-8") as file:
        return json.load(file)


def source_hash(folder):
    """about.json (担当、状態、権利) 以外の中身。RiotArtTest.cpp と同じ計算にする。"""
    total = hashlib.md5()
    for name in sorted(os.listdir(folder)):
        path = os.path.join(folder, name)
        if os.path.isfile(path) and name != "about.json":
            with open(path, "rb") as file:
                total.update(name.encode() + hashlib.md5(file.read()).hexdigest().encode())
    return total.hexdigest()


def linear(color):
    def channel(i):
        c = int(color[i:i + 2], 16) / 255.0
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return u.LinearColor(channel(1), channel(3), channel(5), 1.0)


# --- 形を作る部品。build.py の build(a) に渡す ---

EDGE = 500
# 体の骨と、重みの見本にする標準の人形 (Epic の物。docs/ASSETS.md)
SKELETON = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
DUMMY = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"


class Solid:
    def __init__(self, mesh, bone=None):
        self.mesh = mesh
        self.bone = bone  # 固い物が付く骨。None なら、近くの体と一緒に曲がる

    def on(self, bone):
        self.bone = bone
        return self

    def cut(self, other):
        """other の形をくり抜く。"""
        u.GeometryScript_MeshBooleans.apply_mesh_boolean(self.mesh, u.Transform(), other.mesh, u.Transform(), u.GeometryScriptBooleanOperation.SUBTRACT, u.GeometryScriptMeshBooleanOptions())
        return self

    def moved(self, offset=(0, 0, 0), yaw=0.0, pitch=0.0, roll=0.0, scale=1.0):
        copy = u.DynamicMesh()
        size = u.Vector(*scale) if isinstance(scale, tuple) else u.Vector(scale, scale, scale)
        u.GeometryScript_MeshEdits.append_mesh(copy, self.mesh, u.Transform(u.Vector(*offset), u.Rotator(roll=roll, pitch=pitch, yaw=yaw), size))
        return Solid(copy, self.bone)

    def mirrored(self):
        """左右を裏返した写し。体 (左が +X) に使う。骨の名前の _l は _r になる。"""
        copy = self.moved(scale=(-1, 1, 1))
        copy.bone = self.bone[:-2] + "_r" if self.bone and self.bone.endswith("_l") else self.bone
        return copy


class Kit:
    def __init__(self, slots):
        self.slots = slots
        self._bones = None

    def bone(self, name):
        """標準の骨の位置 (x 左、y 前、z 上)。"""
        if self._bones is None:
            mesh = u.DynamicMesh()
            u.GeometryScript_BoneWeights.copy_bones_from_skeleton(Library.load_asset(SKELETON), mesh)
            places = ((str(b.get_editor_property("name")), b.get_editor_property("world_transform").translation) for b in u.GeometryScript_BoneWeights.get_all_bones_info(mesh)[1])
            self._bones = {key: (at.x, at.y, at.z) for key, at in places}
        return self._bones[name]

    def ring(self, center, along, radius, thickness, slot, sides=20, flat=1.0):
        """along の向きを軸にした輪。腕の帯やベルトに使う。flat は2つ目の向きの縮み。"""
        place = u.Transform(u.Vector(*center), u.MathLibrary.make_rot_from_x(u.Vector(*along)))
        points = []
        for i in range(sides + 1):
            t = i * math.tau / sides
            at = place.transform_location(u.Vector(0, math.cos(t) * radius, math.sin(t) * radius * flat))
            points.append((at.x, at.y, at.z))
        return self.pipe(points, thickness, slot, 8)

    def _options(self, slot):
        if slot not in self.slots:
            fail(f"材質 {slot} が asset.json の materials にない")
        options = u.GeometryScriptPrimitiveOptions()
        options.set_editor_property("material_id", self.slots.index(slot))
        return options

    def _bevel(self, mesh, amount, slot):
        if amount > 0:
            options = u.GeometryScriptMeshBevelOptions()
            options.set_editor_property("bevel_distance", amount)
            # 面取りの面は、保存のときに「角の擦れ」の色を塗るので、材質の番号をずらして印にする。
            options.set_editor_property("set_material_id", EDGE + self.slots.index(slot))
            options.set_editor_property("subdivisions", 1)
            u.GeometryScript_MeshModeling.apply_mesh_polygroup_bevel(mesh, options)
        return Solid(mesh)

    def box(self, at, size, slot, bevel=0.0):
        mesh = u.DynamicMesh()
        Mesh.append_box(mesh, self._options(slot), u.Transform(u.Vector(*at)), *size, origin=u.GeometryScriptPrimitiveOriginMode.CENTER)
        return self._bevel(mesh, bevel, slot)

    def tube(self, at, length, radius, slot, inner=0.0, axis="x", sides=24, bevel=0.0):
        mesh = u.DynamicMesh()
        way = {"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1)}[axis]
        place = u.Transform(u.Vector(*at), u.MathLibrary.make_rot_from_z(u.Vector(*way)))
        Mesh.append_cylinder(mesh, self._options(slot), place, radius, length, sides, origin=u.GeometryScriptPrimitiveOriginMode.CENTER)
        solid = self._bevel(mesh, bevel, slot)
        return solid.cut(self.tube(at, length + 1, inner, slot, axis=axis, sides=sides)) if inner > 0 else solid

    def profile(self, points, width, slot, y=0.0, bevel=0.0):
        """横から見た形 (x, z) を、左右に width の厚みで押し出す。"""
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(points, points[1:] + points[:1]))
        outline = points if area > 0 else points[::-1]
        mesh = u.DynamicMesh()
        place = u.Transform(u.Vector(0, y, 0), u.MathLibrary.make_rot_from_xy(u.Vector(1, 0, 0), u.Vector(0, 0, 1)))
        Mesh.append_simple_extrude_polygon(mesh, self._options(slot), place, [u.Vector2D(*p) for p in outline], width, origin=u.GeometryScriptPrimitiveOriginMode.CENTER)
        return self._bevel(mesh, bevel, slot)


    def ball(self, at, radius, slot, steps=16):
        size = radius if isinstance(radius, tuple) else (radius, radius, radius)
        mesh = u.DynamicMesh()
        Mesh.append_sphere_lat_long(mesh, self._options(slot), u.Transform(u.Vector(*at), u.Rotator(), u.Vector(*size)), 1.0, steps * 3 // 4, steps, origin=u.GeometryScriptPrimitiveOriginMode.CENTER)
        return Solid(mesh)

    def pipe(self, points, radius, slot, sides=12, end=None):
        """点をつなぐ管。end を書くと、終わりの半径へ太さが変わる。"""
        mesh = u.DynamicMesh()
        ring = [u.Vector2D(math.cos(i * math.tau / sides) * radius, math.sin(i * math.tau / sides) * radius) for i in range(sides)]
        path = []
        for i, point in enumerate(points):
            before, after = points[max(i - 1, 0)], points[min(i + 1, len(points) - 1)]
            way = u.Vector(*(b - a for a, b in zip(before, after)))
            path.append(u.Transform(u.Vector(*point), u.MathLibrary.make_rot_from_x(way)))
        Mesh.append_sweep_polygon(mesh, self._options(slot), u.Transform(), ring, path, end_scale=(end or radius) / radius, miter_limit=2.0)
        return Solid(mesh)

    def limb(self, start, stop, radius, end, slot, sides=14):
        """両端の丸い、太さの変わる棒。"""
        mesh = self.pipe([start, stop], radius, slot, sides, end).mesh
        for at, size in ((start, radius), (stop, end)):
            u.GeometryScript_MeshEdits.append_mesh(mesh, self.ball(at, size, slot, sides).mesh, u.Transform())
        return Solid(mesh)

    def lathe(self, points, slot, at=(0, 0, 0), axis="x", sides=28):
        """軸からの距離と軸の上の位置 (半径, 位置) の並びを回した形。"""
        mesh = u.DynamicMesh()
        way = {"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1)}[axis]
        Mesh.append_revolve_path(mesh, self._options(slot), u.Transform(u.Vector(*at), u.MathLibrary.make_rot_from_z(u.Vector(*way))), [u.Vector2D(*p) for p in points], u.GeometryScriptRevolveOptions(), sides, True)
        return Solid(mesh)

    def blend(self, solids, slot, cell=0.6, smooth=12, triangles=3000, folds=0.0):
        """重なった形を1つに溶かし、つなぎ目をならす。布、体、曲面に使う。folds は布のしわの深さ (cm)。"""
        mesh = u.DynamicMesh()
        for solid in solids:
            u.GeometryScript_MeshEdits.append_mesh(mesh, solid.mesh, u.Transform())
        options, grid = u.GeometryScriptSolidifyOptions(), u.GeometryScript3DGridParameters()
        grid.set_editor_property("size_method", u.GeometryScriptGridSizingMethod.GRID_CELL_SIZE)
        grid.set_editor_property("grid_cell_size", cell)
        options.set_editor_property("grid_parameters", grid)
        u.GeometryScript_MeshVoxelProcessing.apply_mesh_solidify(mesh, options)
        ease = u.GeometryScriptIterativeMeshSmoothingOptions()
        ease.set_editor_property("num_iterations", smooth)
        ease.set_editor_property("alpha", 0.3)
        u.GeometryScript_MeshDeformers.apply_iterative_smoothing_to_mesh(mesh, u.GeometryScriptMeshSelection(), ease)
        for deep, often in ((folds, 0.055), (folds * 0.45, 0.16)) if folds else ():
            layer = u.GeometryScriptPerlinNoiseLayerOptions()
            layer.set_editor_property("magnitude", deep)
            layer.set_editor_property("frequency", often)
            noise = u.GeometryScriptPerlinNoiseOptions()
            noise.set_editor_property("base_layer", layer)
            u.GeometryScript_MeshDeformers.apply_perlin_noise_to_mesh2(mesh, u.GeometryScriptMeshSelection(), noise)
        u.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(mesh, triangles, u.GeometryScriptSimplifyMeshOptions())
        u.GeometryScript_Materials.clear_material_i_ds(mesh, self.slots.index(slot))
        return Solid(mesh)


# --- 組み立て ---

def shared_material():
    """全部の素材の親。作るのは unreal/Art/Shared/surface。"""
    return Library.load_asset("/Game/Art/Shared/M_Surface") or fail("先に art build Shared/surface")


# asset.json の materials に書ける項目と、書かないときの値
LOOK_COLORS = {"color": "#FFFFFF", "wear_color": "#B8B8BC", "rim_color": "#9FE6FF"}
LOOK_NUMBERS = {"metallic": 0.0, "roughness": 0.5, "glow": 0.0, "wear": 0.0, "wear_metal": 1.0, "grime": 0.0, "bump": 0.6, "tiling": 1.0, "rim": 0.0}


def parameter(key):
    return "".join(word.capitalize() for word in key.split("_"))


def make_look(folder, asset, slot, values):
    name = f"MI_{asset}_{slot}"
    look = Library.load_asset(f"{folder}/{name}") if Library.does_asset_exist(f"{folder}/{name}") else Tools.create_asset(name, folder, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    Edit.set_material_instance_parent(look, shared_material())
    unknown = set(values) - set(LOOK_COLORS) - set(LOOK_NUMBERS)
    if unknown:
        fail(f"材質 {slot} に知らない項目: {unknown}")
    for key, default in LOOK_COLORS.items():
        Edit.set_material_instance_vector_parameter_value(look, parameter(key), linear(values.get(key, default)))
    for key, default in LOOK_NUMBERS.items():
        Edit.set_material_instance_scalar_parameter_value(look, parameter(key), values.get(key, default))
    Library.save_loaded_asset(look)
    return look


def import_file(path, kind):
    """外の道具 (Blender など) で作ったファイルを一時の場所へ取り込む。"""
    temporary = "/Game/Art/Temporary"
    if Library.does_directory_exist(temporary):
        Library.delete_directory(temporary)
    task = u.AssetImportTask()
    task.filename, task.destination_path, task.automated, task.save = path, temporary, True, False
    Tools.import_asset_tasks([task])
    found = [a for a in (Library.load_asset(p) for p in Library.list_assets(temporary, recursive=True)) if isinstance(a, kind)]
    if not found:
        fail(f"{os.path.basename(path)}: 取り込めない")
    return found


def solids_from_file(path, slots):
    solids = []
    for source in import_file(path, u.StaticMesh):
        mesh = u.DynamicMesh()
        u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh_v2(source, mesh, u.GeometryScriptCopyMeshFromAssetOptions(), u.GeometryScriptMeshReadLOD(), use_section_materials=False)
        names = [str(m.get_editor_property("material_slot_name")) for m in source.get_editor_property("static_materials")]
        for name in names:
            if name not in slots:
                fail(f"{os.path.basename(path)}: 材質の名前 {name} が asset.json の materials にない")
        # 番号を付け替える途中でぶつからないよう、いったん大きい番号へ逃がす。
        for shift in (lambda i, n: (i, 1000 + slots.index(n)), lambda i, n: (1000 + slots.index(n), slots.index(n))):
            for index, name in enumerate(names):
                u.GeometryScript_Materials.remap_material_i_ds(mesh, *shift(index, name))
        solids.append(Solid(mesh))
    return solids


def skin(solids):
    """曲がる形には標準の人形の重みを写し、固い形は1つの骨に付ける。"""
    weights = u.GeometryScript_BoneWeights
    skeleton, source, whole = Library.load_asset(SKELETON), u.DynamicMesh(), u.DynamicMesh()
    u.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(Library.load_asset(DUMMY), source, u.GeometryScriptCopyMeshFromAssetOptions(), u.GeometryScriptMeshReadLOD())
    for solid in solids:
        if not solid.bone:
            u.GeometryScript_MeshEdits.append_mesh(whole, solid.mesh, u.Transform())
    weights.copy_bones_from_skeleton(skeleton, whole)
    weights.transfer_bone_weights_from_mesh(source, whole)
    for solid in solids:
        if solid.bone:
            weights.copy_bones_from_skeleton(skeleton, solid.mesh)
            weights.mesh_create_bone_weights(solid.mesh, True)
            found, index = weights.get_bone_index(solid.mesh, solid.bone)[1:]
            if not found:
                fail(f"骨 {solid.bone} がない")
            weight = u.GeometryScriptBoneWeight()
            weight.set_editor_property("bone_index", index)
            weight.set_editor_property("weight", 1.0)
            weights.set_all_vertex_bone_weights(solid.mesh, [weight])
            u.GeometryScript_MeshEdits.append_mesh(whole, solid.mesh, u.Transform())
    return whole


def use_nanite(asset):
    """細かい形と影を軽く描く仕組み。手元に映す銃と腕には使えない (一人称の描き方に対応していない)。"""
    settings = asset.get_editor_property("nanite_settings")
    settings.set_editor_property("enabled", True)
    asset.set_editor_property("nanite_settings", settings)


def save_mesh(path, solids, slots, looks, sockets, keep_normals, skeletal=False, nanite=False):
    whole = skin(solids) if skeletal else u.DynamicMesh()
    for solid in [] if skeletal else solids:
        u.GeometryScript_MeshEdits.append_mesh(whole, solid.mesh, u.Transform())
    # 頂点の色: 赤は角の擦れ (1 がなし、面取りの面だけ 0)、緑は奥まった所の暗さ (1 が明るい)。
    paint, color = u.GeometryScript_VertexColors, u.GeometryScriptColorFlags()
    paint.set_mesh_constant_vertex_color(whole, u.LinearColor(1, 1, 1, 1), color, True)
    for index in range(len(slots)):
        edge = u.GeometryScript_MeshSelection.select_mesh_elements_by_material_id(whole, EDGE + index)[1]
        paint.set_mesh_selection_vertex_color(whole, edge, u.LinearColor(0, 1, 1, 1), color, True)
        u.GeometryScript_Materials.remap_material_i_ds(whole, EDGE + index, index)
    # 使っている材質だけを、並びを詰めて持たせる。
    ids = u.GeometryScript_List.convert_index_list_to_array(u.GeometryScript_Materials.get_all_triangle_material_i_ds(whole)[1])
    used = sorted(set(ids))
    for index, old in enumerate(used):
        u.GeometryScript_Materials.remap_material_i_ds(whole, old, index)
    if not keep_normals:
        split = u.GeometryScriptSplitNormalsOptions()
        split.set_editor_property("opening_angle_deg", 35.0)
        u.GeometryScript_Normals.compute_split_normals(whole, split, u.GeometryScriptCalculateNormalsOptions())
        u.GeometryScript_UVs.set_mesh_u_vs_from_box_projection(whole, 0, u.Transform(scale=u.Vector(10, 10, 10)), u.GeometryScriptMeshSelection())
    if skeletal:
        if Library.does_asset_exist(path):
            Library.delete_asset(path)
        options = u.GeometryScriptCreateNewSkeletalMeshAssetOptions()
        options.set_editor_property("enable_recompute_tangents", True)
        options.set_editor_property("materials", {slots[i]: looks[slots[i]] for i in used})
        asset, outcome = u.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh(whole, Library.load_asset(SKELETON), path, options)
        if asset and nanite:
            use_nanite(asset)
        return asset or fail(f"{path} を作れない"), len(ids)
    if not Library.does_asset_exist(path):
        u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(whole, path, u.GeometryScriptCreateNewStaticMeshAssetOptions())
    asset = Library.load_asset(path) or fail(f"{path} を作れない")
    options = u.GeometryScriptCopyMeshToAssetOptions()
    options.set_editor_property("enable_recompute_tangents", True)
    options.set_editor_property("replace_materials", True)
    options.set_editor_property("new_materials", [looks[slots[i]] for i in used])
    options.set_editor_property("new_material_slot_names", [slots[i] for i in used])
    u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(whole, asset, options, u.GeometryScriptMeshWriteLOD())
    for name, at in sockets.items():
        socket = asset.find_socket(name)
        if not socket:
            socket = u.StaticMeshSocket(asset)
            socket.set_editor_property("socket_name", name)
            asset.add_socket(socket)
        socket.set_editor_property("relative_location", u.Vector(*at))
    if nanite:
        use_nanite(asset)
    return asset, len(ids)


def build(kind, asset):
    source, folder = os.path.join(ART, kind, asset), f"/Game/Art/{kind}/{asset}"
    contract, recipe = read("contracts.json")[kind], read(kind, asset, "asset.json")
    allowed = contract["required_parts"] + contract["optional_parts"]
    wanted, stamp = {}, source_hash(source)
    if kind in ("Audio", "Music"):
        files = glob.glob(os.path.join(source, "*.wav"))
        if len(files) != 1:
            fail("wav は1つだけ置く")
        path = f"{folder}/{contract['prefix']}_{asset}_Sound"
        # 同じ場所へ上書きする。消してから名前を変えると、消した物が残っていて失敗し、中身が古いまま印だけが新しくなる。
        task = u.AssetImportTask()
        task.filename, task.destination_path, task.destination_name = files[0], folder, path.rsplit("/", 1)[1]
        task.automated, task.replace_existing, task.save = True, True, False
        Tools.import_asset_tasks([task])
        sound = Library.load_asset(path)
        if not task.get_objects() or not isinstance(sound, u.SoundWave):
            fail(f"{os.path.basename(files[0])}: 取り込めない")
        sound.set_editor_property("looping", recipe.get("loop", False))
        wanted[path] = sound
    else:
        slots = list(recipe["materials"])
        looks = {slot: make_look(folder, asset, slot, values) for slot, values in recipe["materials"].items()}
        parts = {}
        if os.path.exists(os.path.join(source, "build.py")):
            spec = importlib.util.spec_from_file_location("recipe", os.path.join(source, "build.py"))
            module = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(module)
            parts.update({name: (solids, False) for name, solids in module.build(Kit(slots)).items()})
        for file in sorted(os.listdir(source)):
            name, extension = os.path.splitext(file)
            if extension.lower() in MESH_FILES:
                parts[name] = (solids_from_file(os.path.join(source, file), slots), True)
        for name, (solids, keep) in parts.items():
            if name not in allowed:
                fail(f"部品 {name} は決まりにない。使えるのは {allowed}")
            path = f"{folder}/{contract['prefix']}_{asset}_{name}"
            wanted[path], count = save_mesh(path, solids, slots, looks, recipe.get("sockets", {}) if name == "Body" else {}, keep, name in contract.get("skeletal_parts", []), name in contract.get("nanite_parts", []))
            u.log(f"RiotPython: {name} 三角形 {count}")
        wanted.update({f"{folder}/MI_{asset}_{slot}": look for slot, look in looks.items()})
    if not wanted:
        fail("元のファイルがない (build.py か、<部品名>.glb / .fbx)")
    for path, saved in wanted.items():
        Library.set_metadata_tag(saved, "RiotSource", stamp)
        Library.save_loaded_asset(saved, False)
    # 元からなくなった部品を、出来上がりからも消す。
    for path in Library.list_assets(folder):
        if path.split(".")[0] not in wanted:
            Library.delete_asset(path)
    if Library.does_directory_exist("/Game/Art/Temporary"):
        Library.delete_directory("/Game/Art/Temporary")
    u.log(f"RiotPython: {kind}/{asset} を {len(wanted)} 個のファイルに保存した")


def build_shared(name):
    spec = importlib.util.spec_from_file_location("shared", os.path.join(ART, "Shared", name, "make.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.build(Tools, Library)


kind, name = os.environ["RIOT_ART"].split("/")
# 名前が all なら、その種類の全部
for each in sorted(os.listdir(os.path.join(ART, kind))) if name == "all" else [name]:
    build_shared(each) if kind == "Shared" else build(kind, each)
