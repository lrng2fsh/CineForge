extends Node3D
var actors: Array[Node3D] = []
var rigs: Array = []
var swords: Array[Node3D] = []
var combat_rig = preload("res://combat_rig.gd").new()
var scene_objects: Dictionary = {}
var camera := Camera3D.new()
var frames: Array
var index := 0
var dialogue = preload("res://dialogue.gd").new()
var visuals = preload("res://visual_style.gd").new()
var environment_fx = preload("res://environment_fx.gd").new()
var style_providers: Dictionary = {
	"voxel": preload("res://style_voxel.gd").new(),
	"lowpoly": preload("res://style_lowpoly.gd").new(),
	"cartoon": preload("res://style_cartoon.gd").new(),
	"anime": preload("res://style_anime.gd").new()
}
var active_style_provider = null
var weather_fx: Node3D = null
var torch_fx: Node3D = null
var environment_root: Node3D = null
var animated_creatures: Array = []
var creature_actions: Array = []
var music_player: AudioStreamPlayer = null
var sfx_events: Array = []
var fade_layer: CanvasLayer
var fade_rect: ColorRect
func box(parent: Node3D, size: Vector3, center: Vector3, color: Color, surface: String = "solid", imported_texture: Texture2D = null) -> MeshInstance3D:
	if active_style_provider != null and active_style_provider.has_method("make_box"):
		return active_style_provider.make_box(parent, size, center, color, surface, visuals, imported_texture)
	return visuals.box(parent, size, center, color, surface, imported_texture)
func build_actor_visuals(actor: Node3D, blocks: Array, frames_list: Array, actor_index: int, imports: Dictionary = {}) -> Dictionary:
	var provider = active_style_provider
	if provider == null:
		provider = style_providers["voxel"]
	return provider.build_actor_visuals(actor, blocks, frames_list, actor_index, imports, visuals, combat_rig)
func add_prop(p: Dictionary):
	var provider = active_style_provider
	if provider == null:
		provider = style_providers["voxel"]
	provider.add_prop(self, p, visuals)
func _ready():
	var target_size := Vector2i(1280, 720)
	var movie_path := "res://movie.json"
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--movie="):
			movie_path = arg.substr(8)
		elif arg.begins_with("--size="):
			var parts := arg.substr(7).split("x", false)
			if parts.size() != 2 or not parts[0].is_valid_int() or not parts[1].is_valid_int():
				push_error("Invalid --size argument: " + arg)
				get_tree().quit(11)
				return
			var width := int(parts[0])
			var height := int(parts[1])
			if width < 160 or height < 90 or width > 4096 or height > 4096:
				push_error("--size out of bounds: " + arg)
				get_tree().quit(11)
				return
			target_size = Vector2i(width, height)
		else:
			push_error("Unknown render argument: " + arg)
			get_tree().quit(11)
			return
	get_window().size = target_size
	var bridge = ClassDB.instantiate("CineForgeBridge")
	if bridge == null:
		get_tree().quit(1)
		return
	var movie_file := FileAccess.open(movie_path, FileAccess.READ)
	if movie_file == null:
		push_error("Cannot open movie JSON: " + movie_path)
		get_tree().quit(5)
		return
	var doc = JSON.parse_string(movie_file.get_as_text())
	movie_file.close()
	if not doc is Dictionary:
		get_tree().quit(5)
		return
	creature_actions = doc.get("creature_actions", []) if doc.get("creature_actions", []) is Array else []
	var style_name := str(doc.get("visual_style", "voxel"))
	if not style_providers.has(style_name):
		push_error("Unsupported visual style: " + style_name)
		get_tree().quit(12)
		return
	active_style_provider = style_providers[style_name]
	var recipe_doc = doc.get("world", {})
	if not recipe_doc is Dictionary:
		get_tree().quit(3)
		return
	var stage: Dictionary = bridge.stage_geometry(recipe_doc)
	if stage.is_empty():
		get_tree().quit(3)
		return
	var set_items: Array = doc.get("set_assets", []).duplicate()
	if doc.has("layout"):
		var layout: Dictionary = doc.layout
		var requests: Array = layout.get("requests", [])
		var generated: Array = bridge.layout_set(requests, int(layout.get("seed", 42)), float(layout.get("extent", 8.0)))
		if generated.size() != requests.size():
			frames.clear()
			get_tree().quit(9)
			return
		set_items.append_array(generated)
	doc["set_assets"] = set_items
	doc.erase("layout")
	frames = bridge.compile_scene(doc)
	if frames.is_empty():
		get_tree().quit(2)
		return
	for j in frames[0].actors.size():
		var actor_id: String = frames[0].actors[j].id
		var recipes: Dictionary = doc.get("appearances", {})
		var recipe: Dictionary = recipes.get(actor_id, {"shirt": [0.2,0.4,0.8] if j == 0 else [0.8,0.2,0.2]})
		var blocks: Array = bridge.character_asset(recipe)
		if blocks.size() < 7 or blocks.size() > 13:
			push_error("Invalid character recipe for actor: " + actor_id)
			frames.clear()
			get_tree().quit(7)
			return
		var import_result: Dictionary = bridge.verify_character_imports(recipe)
		if not bool(import_result.get("ok", false)):
			push_error("Character import rejected for actor " + actor_id + ": " + str(import_result.get("error", "verification failed")))
			frames.clear()
			get_tree().quit(7)
			return
		var imports: Dictionary = import_result.get("imports", {})
		var contract: Dictionary = bridge.role_contract(str(recipe.get("role", "hero")))
		if contract.is_empty():
			push_error("Invalid character role for actor: " + actor_id)
			frames.clear()
			get_tree().quit(7)
			return
		var actor := Node3D.new()
		add_child(actor)
		actor.set_meta("role", str(recipe.get("role", "hero")))
		actor.set_meta("role_contract", contract)
		var built: Dictionary = build_actor_visuals(actor, blocks, frames, j, imports)
		if built.is_empty():
			push_error("Invalid character geometry for actor: " + actor_id)
			actor.queue_free()
			frames.clear()
			get_tree().quit(7)
			return
		actors.append(actor)
		rigs.append(built["limbs"])
		swords.append(built["sword"])
	add_child(dialogue)
	if not dialogue.configure(doc, actors, frames[0].actors):
		frames.clear()
		get_tree().quit(6)
		return
	if doc.has("music"):
		var music_path: String = str(doc.get("music", ""))
		if not music_path.begins_with("res://audio/") or ".." in music_path:
			frames.clear()
			get_tree().quit(10)
			return
		var music_stream := load(music_path) as AudioStream
		if music_stream == null:
			frames.clear()
			get_tree().quit(10)
			return
		music_player = AudioStreamPlayer.new()
		music_player.stream = music_stream
		music_player.volume_db = -9.0
		add_child(music_player)
		music_player.finished.connect(_loop_music)
		music_player.play()
	if doc.has("sfx"):
		var raw_sfx: Variant = doc.get("sfx", [])
		if not raw_sfx is Array or raw_sfx.size() > 128:
			frames.clear()
			get_tree().quit(10)
			return
		for event in raw_sfx:
			if not event is Dictionary:
				frames.clear()
				get_tree().quit(10)
				return
			var sfx_tick: int = int(event.get("tick", -1))
			var sfx_path: String = str(event.get("audio", ""))
			if sfx_tick < 0 or sfx_tick > int(doc.ticks) or not sfx_path.begins_with("res://audio/") or ".." in sfx_path:
				frames.clear()
				get_tree().quit(10)
				return
			var sfx_stream := load(sfx_path) as AudioStream
			if sfx_stream == null:
				frames.clear()
				get_tree().quit(10)
				return
			sfx_events.append({"tick": sfx_tick, "stream": sfx_stream})
	for o in frames[0].objects:
		var mesh := box(self,Vector3(0.3,0.3,0.3),o.position,Color(0.88,0.66,0.28),"wood")
		scene_objects[o.id] = mesh
	for part in stage.parts:
		box(self, part.size, part.position, part.color, part.surface)
	for p in stage.props:
		add_prop(p)
	for light in stage.lights:
		visuals.add_torch_light(self, light, stage.time, stage.biome == "interior")
	for item in set_items:
		var pos: Array = item.get("position", [0,0,0])
		var rgb: Array = item.get("color", [0.5,0.4,0.3])
		if pos.size() != 3 or rgb.size() != 3:
			frames.clear()
			get_tree().quit(8)
			return
		var parts: Array = bridge.prop_asset(item.get("kind", ""), item.get("scale", 1.0), Color(rgb[0],rgb[1],rgb[2]))
		if parts.is_empty():
			frames.clear()
			get_tree().quit(8)
			return
		var root := Node3D.new()
		add_child(root)
		root.position = Vector3(pos[0],pos[1],pos[2])
		root.rotation.y = float(item.get("yaw", 0.0))
		var kind: String = str(item.get("kind", ""))
		var roles: Dictionary = {}
		for part in parts:
			var node: MeshInstance3D = box(root,part.size,part.center,part.color,"wood")
			var role: String = str(part.role)
			node.set_meta("asset_role", role)
			node.set_meta("base_position", node.position)
			if not roles.has(role):
				roles[role] = []
			roles[role].append(node)
		if kind == "dragon":
			var mouth := Vector3(2.2, 2.75, 0.0) * float(item.get("scale", 1.0))
			var embers: Array = []
			for e in 5:
				var ember: MeshInstance3D = box(root, Vector3(0.18, 0.18, 0.18), mouth, Color(1.0, 0.52, 0.14), "flame")
				ember.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
				ember.visible = false
				ember.set_meta("base_position", mouth)
				embers.append(ember)
			animated_creatures.append({"root": root, "roles": roles, "embers": embers, "base_position": root.position, "base_yaw": root.rotation.y, "phase": float(animated_creatures.size()) * 1.7, "scale": float(item.get("scale", 1.0)), "behavior": str(item.get("behavior", "guard")), "id": str(item.get("id", ""))})
	add_child(camera)
	camera.position = Vector3(6,5,9)
	camera.look_at(Vector3(1.5,0.9,0))
	camera.current = true
	visuals.add_lighting(self, stage.time, stage.biome == "interior", stage.fog)
	weather_fx = visuals.add_weather(self, str(stage.get("weather", "clear")), int(recipe_doc.get("seed", 42)))
	torch_fx = visuals.add_torch_fx(self, stage.lights, int(recipe_doc.get("seed", 42)))
	environment_root = environment_fx.add_environment(self, style_name, stage, int(recipe_doc.get("seed", 42)), visuals)
	fade_layer = CanvasLayer.new()
	fade_layer.layer = 20
	add_child(fade_layer)
	fade_rect = ColorRect.new()
	fade_rect.color = Color(0, 0, 0, 0)
	fade_rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	fade_layer.add_child(fade_rect)
	fade_rect.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
func _process(_delta):
	if frames.is_empty():
		return
	var f: Dictionary = frames[index]
	camera.position = f.camera
	camera.look_at(f.target)
	visuals.update_weather(weather_fx, index)
	visuals.update_torch_fx(torch_fx, index)
	var actor_positions: Array = []
	for sample in f.actors:
		if bool(sample.get("visible", true)):
			actor_positions.append(sample.position)
	environment_fx.update_environment(environment_root, index, camera, actor_positions)
	_animate_creatures(index, actor_positions, f.actors)
	var fade_color: Color = f.get("fade_color", Color(0, 0, 0))
	fade_rect.color = Color(fade_color.r, fade_color.g, fade_color.b, clampf(float(f.get("fade", 0.0)), 0.0, 1.0))
	for j in actors.size():
		var sample: Dictionary = f.actors[j]
		combat_rig.apply(actors[j], rigs[j], swords[j], sample)
	var visible_actors: Dictionary = {}
	for sample in f.actors:
		visible_actors[str(sample.id)] = bool(sample.get("visible", true))
	for o in f.objects:
		var mesh: Node3D = scene_objects[o.id]
		mesh.position = o.position
		var owner_id: String = str(o.get("owner", ""))
		mesh.visible = owner_id.is_empty() or bool(visible_actors.get(owner_id, true))
	dialogue.advance(index)
	dialogue.clamp_bubbles(camera, get_viewport().get_visible_rect().size)
	for event in sfx_events:
		if index == int(event.tick):
			var sfx_player := AudioStreamPlayer.new()
			sfx_player.stream = event.stream
			sfx_player.volume_db = -3.0
			add_child(sfx_player)
			sfx_player.finished.connect(sfx_player.queue_free)
			sfx_player.play()
	index += 1
	if index >= frames.size():
		if music_player != null:
			music_player.stop()
			music_player.stream = null
		for child in get_children():
			if child is AudioStreamPlayer:
				child.stop()
				child.stream = null
				child.free()
		get_tree().quit()
func _animate_creatures(tick: int, actor_positions: Array = [], actor_samples: Array = []) -> void:
	var t: float = float(tick)
	for record in animated_creatures:
		var root: Node3D = record["root"]
		var roles: Dictionary = record["roles"]
		var phase: float = float(record["phase"])
		var base: Vector3 = record["base_position"]
		var scale_factor: float = float(record["scale"])
		var behavior: String = str(record.get("behavior", "guard"))
		var creature_id: String = str(record.get("id", ""))
		var directed_position: Vector3 = base
		var directed_yaw: float = float(record["base_yaw"])
		var directed_move: bool = false
		var forced_breath: bool = false
		var directed_face: bool = false
		var has_directed_target: bool = false
		var directed_target_pos: Vector3 = Vector3.ZERO
		var roaring: bool = false
		var vertical_offset: float = 0.0
		for action in creature_actions:
			if str(action.get("asset", "")) != creature_id:
				continue
			var a_begin: int = int(action.get("begin", 0))
			var a_end: int = int(action.get("end", 0))
			if a_end <= a_begin:
				continue
			var kind: String = str(action.get("kind", ""))
			if kind == "move" and action.has("destination"):
				var d: Array = action.get("destination", [0, 0, 0])
				var dest := Vector3(float(d[0]), float(d[1]), float(d[2]))
				if tick >= a_end:
					directed_position = dest
				elif tick >= a_begin:
					var u: float = float(tick - a_begin) / float(a_end - a_begin)
					u = u * u * (3.0 - 2.0 * u)
					directed_position = directed_position.lerp(dest, u)
					var dx_m: float = dest.x - directed_position.x
					var dz_m: float = dest.z - directed_position.z
					if absf(dx_m) + absf(dz_m) > 0.01:
						directed_yaw = atan2(-dz_m, dx_m)
					directed_move = true
			elif tick >= a_begin and tick < a_end:
				var ua: float = float(tick - a_begin) / float(a_end - a_begin)
				if kind in ["breath", "face", "roar"] and action.has("target"):
					var target_id: String = str(action.get("target", ""))
					for sample in actor_samples:
						if str(sample.get("id", "")) == target_id and bool(sample.get("visible", true)):
							has_directed_target = true
							directed_target_pos = sample.position
							break
				if kind == "breath":
					forced_breath = true
					directed_move = false
					root.set_meta("creature_state", "breath")
				elif kind == "face":
					directed_face = true
					directed_move = false
				elif kind == "roar":
					roaring = true
				elif kind == "takeoff":
					vertical_offset = 2.6 * (ua * ua * (3.0 - 2.0 * ua))
				elif kind == "land":
					vertical_offset = 2.6 * (1.0 - ua * ua * (3.0 - 2.0 * ua))
		var effective_base: Vector3 = directed_position
		var nearest_dist: float = 1.0e9
		var nearest_pos: Vector3 = effective_base
		for p in actor_positions:
			if p is Vector3:
				var d: float = Vector2(effective_base.x - p.x, effective_base.z - p.z).length()
				if d < nearest_dist:
					nearest_dist = d
					nearest_pos = p
		var state: String = "idle"
		if forced_breath:
			state = "breath"
		elif roaring:
			state = "roar"
		elif directed_face:
			state = "face"
		elif directed_move:
			state = "move"
		elif behavior == "patrol":
			state = "patrol"
		elif behavior == "guard":
			if nearest_dist < 4.2:
				state = "attack"
			elif nearest_dist < 8.5:
				state = "alert"
			else:
				state = "patrol"
		root.set_meta("creature_state", state)
		var position: Vector3 = effective_base
		if behavior == "patrol" and state == "patrol":
			position += Vector3(cos(t * 0.018 + phase) * 1.1 * scale_factor, 0.0, sin(t * 0.018 + phase) * 1.1 * scale_factor)
		position.y += 0.16 * sin(t * 0.065 + phase) * scale_factor + vertical_offset
		if state in ["attack", "breath"]:
			position.y += 0.12 * absf(sin(t * 0.11 + phase)) * scale_factor
		root.position = position
		var yaw: float = directed_yaw + 0.10 * sin(t * 0.028 + phase)
		if has_directed_target:
			var dx_t: float = directed_target_pos.x - position.x
			var dz_t: float = directed_target_pos.z - position.z
			if absf(dx_t) + absf(dz_t) > 0.01:
				yaw = atan2(-dz_t, dx_t) + 0.12 * sin(t * 0.09 + phase)
		elif forced_breath or roaring:
			var dx_f: float = nearest_pos.x - position.x
			var dz_f: float = nearest_pos.z - position.z
			if nearest_dist < 1.0e8 and absf(dx_f) + absf(dz_f) > 0.01:
				yaw = atan2(-dz_f, dx_f) + 0.14 * sin(t * 0.09 + phase)
		elif not directed_move and behavior == "guard" and state in ["alert", "attack"] and nearest_dist < 1.0e8:
			var dx: float = nearest_pos.x - position.x
			var dz: float = nearest_pos.z - position.z
			if absf(dx) + absf(dz) > 0.01:
				yaw = atan2(-dz, dx) + 0.14 * sin(t * 0.09 + phase)
		root.rotation.y = yaw
		if roaring:
			position.y += 0.12 * absf(sin(t * 0.22 + phase))
		var flap_speed: float = 0.32 if state in ["attack", "breath", "move"] else 0.19
		var flap_strength: float = 0.46 if state in ["attack", "breath", "move"] else 0.32
		var flap: float = sin(t * flap_speed + phase)
		for node in roles.get("wing", []):
			var side: float = signf((node.get_meta("base_position", Vector3.ZERO) as Vector3).z)
			node.rotation.x = side * flap_strength * flap
		var sway_scale: float = 1.6 if state in ["attack", "breath", "roar"] else 1.0
		for role in ["tail", "neck", "head", "snout", "jaw", "horn", "eye", "spine"]:
			for node in roles.get(role, []):
				var base_pos: Vector3 = node.get_meta("base_position", Vector3.ZERO)
				var sway: float = (0.10 if role == "tail" else 0.04) * sway_scale
				node.rotation.y = sway * sin(t * 0.11 + phase + base_pos.x * 1.6)
				node.rotation.x = (0.06 if role in ["wing", "tail", "head"] else 0.02) * sway_scale * sin(t * 0.14 + phase + base_pos.z)
		var period: float = 72.0 if state in ["attack", "breath"] else 150.0
		var window: float = 44.0 if state in ["attack", "breath"] else 26.0
		var breath_cycle: float = fposmod(t + phase * 17.0, period)
		var breathing: bool = forced_breath or state == "attack" or (state == "alert" and breath_cycle < window)
		for i in record["embers"].size():
			var ember: MeshInstance3D = record["embers"][i]
			ember.visible = breathing
			if breathing:
				var cycle_u: float = breath_cycle / period
				var local_u: float = fposmod(cycle_u * period / window, 1.0) if state != "attack" else fposmod((t + phase * 17.0), window) / window
				var mouth: Vector3 = ember.get_meta("base_position", Vector3.ZERO)
				ember.position = mouth + Vector3((0.2 + local_u * 2.4) * scale_factor, (0.08 + local_u * 0.35) * sin(i * 1.7 + phase) * scale_factor, ((i - 2) * 0.16) * local_u * scale_factor)
				var ember_scale: float = (0.6 + local_u * 1.1) * scale_factor
				ember.scale = Vector3(ember_scale, ember_scale, ember_scale)
func _loop_music():
	if not frames.is_empty() and index < frames.size():
		music_player.play()
