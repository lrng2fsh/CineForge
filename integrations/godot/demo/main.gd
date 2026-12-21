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
var weather_fx: Node3D = null
var torch_fx: Node3D = null
var music_player: AudioStreamPlayer = null
var sfx_events: Array = []
var fade_layer: CanvasLayer
var fade_rect: ColorRect
func box(parent: Node3D, size: Vector3, center: Vector3, color: Color, surface: String = "solid", imported_texture: Texture2D = null) -> MeshInstance3D:
	return visuals.box(parent, size, center, color, surface, imported_texture)
func build_actor_visuals(actor: Node3D, blocks: Array, frames_list: Array, actor_index: int, imports: Dictionary = {}) -> Dictionary:
	var base_roles := ["head", "torso", "left_arm", "right_arm", "left_leg", "right_leg", "hair"]
	if blocks.size() < 7 or blocks.size() > 13:
		return {}
	for i in blocks.size():
		if not blocks[i] is Dictionary:
			return {}
		var entry: Dictionary = blocks[i]
		for key in ["role", "center", "size", "color"]:
			if not entry.has(key):
				return {}
		if i < base_roles.size() and str(entry["role"]) != base_roles[i]:
			return {}
	var limbs: Array[Node3D] = []
	var sword: Node3D = null
	var head_pivot: Node3D = null
	var head_rig: Dictionary = {}
	var skin_color := Color(0.65, 0.45, 0.32)
	var accessories: Array = []
	var imported_texture: Texture2D = null
	if bool(imports.get("has_texture", false)):
		var texture_data: Dictionary = imports.get("texture", {})
		var image := Image.new()
		var image_error: Error = image.load_png_from_buffer(texture_data.get("bytes", PackedByteArray()))
		if image_error != OK or image.get_width() != int(texture_data.get("width", 0)) or image.get_height() != int(texture_data.get("height", 0)):
			return {}
		imported_texture = ImageTexture.create_from_image(image)
	for i in blocks.size():
		var b: Dictionary = blocks[i]
		var color: Color = b["color"]
		var role: String = str(b["role"])
		var center: Vector3 = b["center"]
		var size: Vector3 = b["size"]
		if role == "head":
			skin_color = color
			# Head, hair, head accessories and face features share a neck pivot
			# so yaw/pitch/roll keeps every feature anchored.
			head_pivot = Node3D.new()
			head_pivot.name = "HeadPivot"
			actor.add_child(head_pivot)
			head_pivot.position = center + Vector3(0, -size.y / 2.0, 0)
			var head_mesh := box(head_pivot, size, center - head_pivot.position, color, "skin")
			head_mesh.set_meta("character_role", role)
			head_rig = {"center": center - head_pivot.position, "size": size}
		elif role == "hair":
			if head_pivot == null:
				return {}
			var hair_mesh := box(head_pivot, size, center - head_pivot.position, color, "wood")
			hair_mesh.set_meta("character_role", role)
		elif role == "torso":
			# A verified user texture replaces the procedural torso surface only.
			var torso_mesh := box(actor, size, center, Color.WHITE if imported_texture != null else color, "cloth", imported_texture)
			torso_mesh.set_meta("character_role", role)
			if imported_texture != null:
				torso_mesh.set_meta("asset_import_id", str(imports.texture.get("import_id", "")))
				torso_mesh.set_meta("asset_sha256", str(imports.texture.get("sha256", "")))
				torso_mesh.set_meta("asset_license", str(imports.texture.get("license", "")))
				torso_mesh.set_meta("asset_author", str(imports.texture.get("author", "")))
		elif role in ["left_arm", "right_arm", "left_leg", "right_leg"]:
			var pivot := Node3D.new()
			actor.add_child(pivot)
			pivot.position = center + Vector3(0, size.y / 2.0, 0)
			var limb_mesh := box(pivot, size, Vector3(0, -size.y / 2.0, 0), color, "cloth")
			limb_mesh.set_meta("character_role", role)
			limbs.append(pivot)
			if role == "left_arm":
				combat_rig.register_rig_node(actor, "left_arm", pivot)
				combat_rig.register_hand(actor, pivot, size, visuals, skin_color, "left_hand")
			elif role == "right_arm":
				combat_rig.register_rig_node(actor, "right_arm", pivot)
				var hand: Node3D = combat_rig.register_hand(actor, pivot, size, visuals, skin_color, "right_hand")
				# Only allocate a weapon mesh if this actor ever equips one.
				for frame in frames_list:
					if bool(frame.actors[actor_index].get("sword", false)):
						sword = combat_rig.make_sword(visuals, hand, size.y)
						break
			elif role == "left_leg":
				combat_rig.register_rig_node(actor, "left_leg", pivot)
			elif role == "right_leg":
				combat_rig.register_rig_node(actor, "right_leg", pivot)
		elif i >= base_roles.size():
			if not b.has("attach"):
				return {}
			var attach: String = str(b["attach"])
			var surface := "solid"
			if role == "scarf" or role.begins_with("hat_"):
				surface = "cloth"
			elif role == "backpack":
				surface = "wood"
			if attach == "head":
				if head_pivot == null:
					return {}
				var head_accessory := box(head_pivot, size, center - head_pivot.position, color, surface)
				head_accessory.set_meta("character_role", role)
				head_accessory.set_meta("attach", attach)
				accessories.append({"role": role, "attach": attach, "node": head_accessory})
			elif attach == "torso" or attach == "actor":
				var torso_accessory := box(actor, size, center, color, surface)
				torso_accessory.set_meta("character_role", role)
				torso_accessory.set_meta("attach", attach)
				accessories.append({"role": role, "attach": attach, "node": torso_accessory})
			else:
				return {}
		else:
			return {}
	if bool(imports.get("has_mesh", false)):
		var mesh_data: Dictionary = imports.get("mesh", {})
		var vertices: PackedVector3Array = mesh_data.get("vertices", PackedVector3Array())
		var indices: PackedInt32Array = mesh_data.get("indices", PackedInt32Array())
		if vertices.is_empty() or vertices.size() > 4096 or indices.is_empty() or indices.size() % 3 != 0 or indices.size() > 8192 * 3:
			return {}
		var scale := float(mesh_data.get("scale", 1.0))
		if not is_finite(scale) or scale < 0.05 or scale > 5.0:
			return {}
		for vertex in vertices:
			if not is_finite(vertex.x) or not is_finite(vertex.y) or not is_finite(vertex.z):
				return {}
		var surface := SurfaceTool.new()
		surface.begin(Mesh.PRIMITIVE_TRIANGLES)
		for vertex_index in indices:
			if vertex_index < 0 or vertex_index >= vertices.size():
				return {}
			surface.add_vertex(vertices[vertex_index] * scale)
		surface.generate_normals()
		var imported_mesh := surface.commit()
		if imported_mesh == null:
			return {}
		var mesh_node := MeshInstance3D.new()
		mesh_node.name = "ImportedCharacterMesh"
		mesh_node.mesh = imported_mesh
		var mesh_material := StandardMaterial3D.new()
		mesh_material.albedo_color = mesh_data.get("color", Color(0.78, 0.78, 0.80))
		mesh_material.roughness = 1.0
		# OBJ winding is user-authored and may face either direction.
		mesh_material.cull_mode = BaseMaterial3D.CULL_DISABLED
		mesh_node.material_override = mesh_material
		var attach := str(mesh_data.get("attach", ""))
		if attach == "head":
			if head_pivot == null:
				return {}
			head_pivot.add_child(mesh_node)
			mesh_node.position = mesh_data.get("offset", Vector3.ZERO) - head_pivot.position
		elif attach == "torso":
			actor.add_child(mesh_node)
			mesh_node.position = mesh_data.get("offset", Vector3.ZERO)
		else:
			return {}
		mesh_node.set_meta("character_role", "imported_mesh")
		mesh_node.set_meta("attach", attach)
		mesh_node.set_meta("asset_import_id", str(mesh_data.get("import_id", "")))
		mesh_node.set_meta("asset_sha256", str(mesh_data.get("sha256", "")))
		mesh_node.set_meta("asset_license", str(mesh_data.get("license", "")))
		mesh_node.set_meta("asset_author", str(mesh_data.get("author", "")))
		accessories.append({"role": "imported_mesh", "attach": attach, "node": mesh_node})
	if head_pivot != null:
		var face = visuals.add_face(head_pivot, head_rig)
		actor.set_meta("head_pivot", head_pivot)
		actor.set_meta("face_rig", face.get_meta("face_rig"))
		actor.set_meta("face_root", face)
		actor.set_meta("face_mouth", head_pivot.get_meta("face_mouth"))
	return {"limbs": limbs, "sword": sword, "head_pivot": head_pivot, "skin_color": skin_color, "accessories": accessories}
func add_prop(p: Dictionary):
	var pos: Vector3 = p.position
	var scale_factor: float = p.scale
	if p.kind == 0:
		box(self, Vector3(0.25,1.4,0.25)*scale_factor, pos+Vector3(0,0.7,0)*scale_factor, Color(0.48,0.31,0.17), "wood")
		box(self, Vector3(1.2,1.2,1.2)*scale_factor, pos+Vector3(0,1.7,0)*scale_factor, Color(0.31,0.59,0.25), "leaf")
		box(self, Vector3(0.8,0.6,0.8)*scale_factor, pos+Vector3(0,2.4,0)*scale_factor, Color(0.42,0.68,0.29), "leaf")
	else:
		box(self, Vector3(0.8,0.5,0.7)*scale_factor, pos+Vector3(0,0.25,0)*scale_factor, Color(0.51,0.56,0.59), "stone")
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
		for part in parts:
			box(root,part.size,part.center,part.color,"wood")
	add_child(camera)
	camera.position = Vector3(6,5,9)
	camera.look_at(Vector3(1.5,0.9,0))
	camera.current = true
	visuals.add_lighting(self, stage.time, stage.biome == "interior", stage.fog)
	weather_fx = visuals.add_weather(self, str(stage.get("weather", "clear")), int(recipe_doc.get("seed", 42)))
	torch_fx = visuals.add_torch_fx(self, stage.lights, int(recipe_doc.get("seed", 42)))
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
func _loop_music():
	if not frames.is_empty() and index < frames.size():
		music_player.play()
