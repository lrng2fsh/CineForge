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
func box(parent: Node3D, size: Vector3, center: Vector3, color: Color, surface: String = "solid") -> MeshInstance3D:
	return visuals.box(parent, size, center, color, surface)
func build_actor_visuals(actor: Node3D, blocks: Array, frames_list: Array, actor_index: int) -> Dictionary:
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
			var torso_mesh := box(actor, size, center, color, "cloth")
			torso_mesh.set_meta("character_role", role)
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
	get_window().size = Vector2i(1280, 720)
	var bridge = ClassDB.instantiate("CineForgeBridge")
	if bridge == null:
		get_tree().quit(1)
		return
	var doc = JSON.parse_string(FileAccess.get_file_as_string("res://movie.json"))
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
		var built: Dictionary = build_actor_visuals(actor, blocks, frames, j)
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
func _process(_delta):
	if frames.is_empty():
		return
	var f: Dictionary = frames[index]
	camera.position = f.camera
	camera.look_at(f.target)
	for j in actors.size():
		var sample: Dictionary = f.actors[j]
		combat_rig.apply(actors[j], rigs[j], swords[j], sample)
	for o in f.objects:
		var mesh: Node3D = scene_objects[o.id]
		mesh.position = o.position
	dialogue.advance(index)
	index += 1
	if index >= frames.size():
		get_tree().quit()
