extends SceneTree
## Godot 版から、Unreal 版が使う数値、マップ、正解の値 (golden) を書き出す。
## 実行: unreal/tools/dev.ps1 golden
##
## - unreal/Tests/golden/*.json      元の GDScript の計算結果。C++ の移植が同じ値を返すか比べる
## - unreal/Tests/golden/data/*.json 上の計算に使った数値 (.tres に書かれていない初期値も含む)
## 引数 overwrite-live-data を付けたときだけ、次も書き直す (Unreal 側での調整は消える):
## - unreal/Content/Data/*.json      調整用の数値
## - unreal/Content/Data/maps/*.json マップの当たりのある形、復活地点、銃の置き場所
##
## 座標は、ここで Unreal の向き (X 前、Y 右、Z 上、左手系) へ変える。長さはメートルのまま。

const OUT_DATA: String = "res://unreal/Content/Data/"
const OUT_GOLDEN: String = "res://unreal/Tests/golden/"
const TICK: float = 1.0 / 60.0

var _random: RandomNumberGenerator = RandomNumberGenerator.new()


func _initialize() -> void:
	_random.seed = 20261216
	# 今の数値 (Content/Data) は Unreal 側で調整していくので、頼まれたときだけ上書きする。
	if OS.get_cmdline_user_args().has("overwrite-live-data"):
		_export_data(OUT_DATA)
		_export_maps()
	_export_data(OUT_GOLDEN + "data/")
	_export_golden()
	quit(0)


# --- 数値 ---------------------------------------------------------------


func _export_data(folder: String) -> void:
	_write(folder + "player.json", _fields(load("res://config/player_settings.tres")))
	_write(folder + "versus.json", _fields(load("res://config/versus_settings.tres")))
	_write(folder + "fists.json", _fields(load("res://config/fist_settings.tres")))
	_write(folder + "bot.json", _fields(load("res://config/bot_settings.tres")))
	_write(folder + "net.json", _fields(load("res://config/net_settings.tres")))
	_write(folder + "weapons.json", _folder("res://config/weapons/"))
	_write(folder + "characters.json", _folder("res://config/characters/"))
	_write(folder + "abilities.json", _folder("res://config/abilities/"))


func _folder(path: String) -> Dictionary:
	var all: Dictionary = {}
	for file: String in DirAccess.get_files_at(path):
		if file.ends_with(".tres"):
			all[file.get_basename()] = _fields(load(path + file))
	return all


## スクリプトで宣言した書き出し用の変数をすべて集める。絵の参照は Unreal では使わないので除く。
func _fields(resource: Resource) -> Dictionary:
	var out: Dictionary = {}
	for property: Dictionary in resource.get_property_list():
		if not (property["usage"] & PROPERTY_USAGE_SCRIPT_VARIABLE) or not (property["usage"] & PROPERTY_USAGE_STORAGE):
			continue
		var value: Variant = resource.get(property["name"])
		if property["class_name"] == &"Texture2D" or value is Texture2D or value is Vector2:
			continue
		out[property["name"]] = _plain(value)
	return out


func _plain(value: Variant) -> Variant:
	if value is Array:
		return (value as Array).map(_plain)
	if value is Resource:
		# 防壁の音は、弾が壁に当たる音 (wall) と名前がぶつかるので替える。
		if (value as Resource).resource_path.ends_with("abilities/wall.wav"):
			return "barrier"
		return (value as Resource).resource_path.get_file().get_basename()
	if value is Color:
		return "#" + (value as Color).to_html(false)
	if value is Vector3:
		# 大きさ (幅、高さ、厚さ) なので、向きの変換はしない。
		return [value.x, value.y, value.z]
	if value == null:
		return ""
	return value


# --- マップ -------------------------------------------------------------


func _export_maps() -> void:
	for file: String in DirAccess.get_files_at("res://config/maps/"):
		var info: Resource = load("res://config/maps/" + file)
		var packed: Variant = info.get("scene")
		var root: Node = (packed as PackedScene).instantiate() if packed is PackedScene else (load(str(packed)) as PackedScene).instantiate()
		var shapes: Array = []
		var spawns: Array = []
		var guns: Array = []
		for node: Node in root.find_children("*", "Node3D", true, false):
			var place: Transform3D = _transform_in(node as Node3D, root)
			if node is CSGBox3D:
				var box: CSGBox3D = node as CSGBox3D
				shapes.append(_shape(box, "box", place, box.size, box.use_collision))
			elif node is CSGCylinder3D:
				var cylinder: CSGCylinder3D = node as CSGCylinder3D
				var size: Vector3 = Vector3(cylinder.radius * 2.0, cylinder.height, cylinder.radius * 2.0)
				shapes.append(_shape(cylinder, "cylinder", place, size, cylinder.use_collision))
			elif node is CollisionShape3D and (node as CollisionShape3D).shape is BoxShape3D and not node.get_parent() is Area3D:
				shapes.append(_shape(node, "blocker", place, ((node as CollisionShape3D).shape as BoxShape3D).size, true))
			elif node is Marker3D:
				spawns.append({"pos": _point(place.origin), "yaw": -rad_to_deg(place.basis.get_euler().y)})
			elif node is GunPickup:
				guns.append({"gun": _plain((node as GunPickup).gun), "pos": _point(place.origin)})
		_write(OUT_DATA + "maps/" + file.get_basename() + ".json", {"shapes": shapes, "spawns": spawns, "guns": guns})
		root.free()


## axes は、形の X、Y、Z 軸が Unreal の世界で向く向き。size はその軸に沿った長さ。
func _shape(node: Node, kind: String, place: Transform3D, size: Vector3, solid: bool) -> Dictionary:
	var basis: Basis = place.basis.orthonormalized()
	var scale: Vector3 = place.basis.get_scale()
	return {
		"name": str(node.name), "kind": kind, "solid": solid, "pos": _point(place.origin),
		# 形の軸も Unreal の並び (前、右、上) にする。
		"axes": [_point(-basis.z), _point(basis.x), _point(basis.y)],
		"size": [size.z * scale.z, size.x * scale.x, size.y * scale.y],
	}


func _transform_in(node: Node3D, root: Node) -> Transform3D:
	var place: Transform3D = node.transform
	var parent: Node = node.get_parent()
	while parent != null and parent != root:
		if parent is Node3D:
			place = (parent as Node3D).transform * place
		parent = parent.get_parent()
	return place


# --- 正解の値 -----------------------------------------------------------


func _export_golden() -> void:
	_write(OUT_GOLDEN + "motion.json", _golden_motion())
	_write(OUT_GOLDEN + "weapons.json", _golden_weapons())
	_write(OUT_GOLDEN + "regen.json", _golden_regen())
	_write(OUT_GOLDEN + "abilities.json", _golden_abilities())
	_write(OUT_GOLDEN + "hits.json", _golden_hits())


func _golden_motion() -> Array:
	var s: PlayerSettings = load("res://config/player_settings.tres")
	var rows: Array = []
	for i: int in 400:
		var velocity: Vector3 = _flat() * _random.randf_range(0.0, 14.0)
		var yaw: float = _random.randf_range(-PI, PI)
		var input: Vector2 = Vector2(_random.randi_range(-1, 1), _random.randi_range(-1, 1))
		var direction: Vector3 = PlayerMotion.wish_direction(input, yaw)
		var speed: float = [s.walk_speed, s.sprint_speed, s.crouch_speed][i % 3]
		var delta: float = [1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0][i % 3]
		var wall: Vector3 = _flat()
		var tap_direction: Vector3 = direction if not direction.is_zero_approx() else wall
		rows.append({
			"v": _point(velocity), "yaw": -yaw, "forward": -input.y, "right": input.x, "speed": speed, "dt": delta, "wall": _point(wall),
			"tap_dir": _point(tap_direction),
			"wish": _point(direction),
			"ground": _point(PlayerMotion.ground_velocity(velocity, direction, speed, s, delta)),
			"air": _point(PlayerMotion.air_velocity(velocity, direction, s, delta)),
			"tap": _point(PlayerMotion.tap_strafe_velocity(velocity, tap_direction, s)),
			"wall_jump": _point(PlayerMotion.wall_jump_velocity(velocity, wall, s.wall_jump_push_speed)),
			"slide": _point(PlayerMotion.slide_velocity(velocity, direction, s, delta)),
		})
	return rows


## 銃ごとに、決まった操作を 20 秒ぶん流し、更新ごとの結果を残す。
func _golden_weapons() -> Dictionary:
	var all: Dictionary = {}
	for file: String in DirAccess.get_files_at("res://config/weapons/"):
		if not file.ends_with(".tres"):
			continue
		var settings: WeaponSettings = load("res://config/weapons/" + file)
		var state: WeaponState = WeaponState.new(settings)
		var ops: Array = []
		var rows: Array = []
		var held: bool = false
		for tick: int in 1200:
			var op: int = 0
			if _random.randf() < 0.02:
				held = not held
			if held:
				op |= 1
			if _random.randf() < 0.05:
				op |= 2
				state.request_fire()
			if _random.randf() < 0.004:
				op |= 4
				state.start_reload()
			if _random.randf() < 0.002:
				op |= 8
				state.add_reserve(settings.pickup_ammo)
			if _random.randf() < 0.002:
				op |= 16
				state.cancel_reload()
				state.delay(settings.draw_time)
			var result: int = state.advance(TICK, held and settings.automatic)
			ops.append(op)
			rows.append([result, state.ammo, state.reserve, state.reload_left, state.heat, state.spin])
		var falloff: Array = []
		for distance: int in range(0, 160, 5):
			falloff.append([distance, Ballistics.falloff(settings, distance)])
		all[file.get_basename()] = {"dt": TICK, "ops": ops, "rows": rows, "falloff": falloff}
	return all


func _golden_regen() -> Array:
	var settings: VersusSettings = load("res://config/versus_settings.tres")
	var out: Array = []
	for character: CharacterSettings in settings.characters:
		var regen: HealthRegen = HealthRegen.new(settings, character)
		var health: int = 1
		var rows: Array = []
		for tick: int in 900:
			health += regen.advance(TICK, health, character.max_health)
			if tick == 400:
				health = maxi(health - 50, 1)
				regen.reset()
			rows.append(health)
		out.append({"character": character.resource_path.get_file().get_basename(), "dt": TICK, "hurt_tick": 400, "hurt": 50, "rows": rows})
	return out


func _golden_abilities() -> Array:
	var settings: VersusSettings = load("res://config/versus_settings.tres")
	var out: Array = []
	for character: CharacterSettings in settings.characters:
		var state: AbilityState = AbilityState.new(character.skill, character.ult)
		var ops: Array = []
		var rows: Array = []
		for tick: int in 3600:
			var op: int = 0
			if _random.randf() < 0.01:
				op |= 1
				state.use(AbilityState.Slot.SKILL)
			if _random.randf() < 0.01:
				op |= 2
				state.use(AbilityState.Slot.ULT)
			if _random.randf() < 0.02:
				op |= 4
				state.add_damage(27.0)
			if _random.randf() < 0.0005:
				op |= 8
				state.end_effects()
			var alive: bool = (tick / 300) % 5 != 4
			if alive:
				op |= 16
			state.advance(TICK, alive)
			ops.append(op)
			if tick % 10 == 0:
				rows.append([tick, state.skill_left, state.ult_charge, state.skill_uses, state.ult_uses, state.speed_multiplier(), state.damage_taken_multiplier(), state.heal_per_second(), state.reveal_radius()])
		out.append({"character": character.resource_path.get_file().get_basename(), "dt": TICK, "ops": ops, "rows": rows})
	return out


func _golden_hits() -> Array:
	var rows: Array = []
	for i: int in 600:
		var height: float = _random.randf_range(1.1, 1.8)
		var pose: PoseHistory.Pose = PoseHistory.Pose.new(0.0, Vector3.ZERO, 0.0, 0.0, height, true, 0)
		var from: Vector3 = _flat() * _random.randf_range(1.0, 20.0) + Vector3.UP * _random.randf_range(0.2, 4.0)
		var aim: Vector3 = Vector3(_random.randf_range(-0.5, 0.5), _random.randf_range(-0.1, 2.0), _random.randf_range(-0.5, 0.5))
		var direction: Vector3 = from.direction_to(aim)
		var hit: Array = LagCompensation.hit_body(from, direction, 100.0, pose)
		rows.append({"from": _point(from), "dir": _point(direction), "height": height, "hit": hit})
	return rows


# --- 道具 ---------------------------------------------------------------


func _flat() -> Vector3:
	return Vector3.FORWARD.rotated(Vector3.UP, _random.randf_range(-PI, PI))


## Godot (x 右、y 上、-z 前) → Unreal (x 前、y 右、z 上)。
func _point(v: Vector3) -> Array:
	return [-v.z, v.x, v.y]


func _write(path: String, data: Variant) -> void:
	var readable: bool = path.begins_with(OUT_DATA) or path.contains("/data/")
	var indent: String = "\t" if readable else ""
	var file: FileAccess = FileAccess.open(path, FileAccess.WRITE)
	if file == null:
		push_error("書けない: " + path)
		return
	file.store_string(JSON.stringify(data, indent, false, not readable) + "\n")
	print("書き出し: ", path)
