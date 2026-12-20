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
		if blocks.size() != 7:
			frames.clear()
			get_tree().quit(7)
			return
		var actor := Node3D.new()
		add_child(actor)
		actors.append(actor)
		var limbs: Array[Node3D] = []
		var sword: Node3D = null
		for i in blocks.size():
			var b: Dictionary = blocks[i]
			var color: Color = b.color
			if i >= 2 and i < 6:
				var pivot := Node3D.new()
				actor.add_child(pivot)
				pivot.position = b.center + Vector3(0,b.size.y/2,0)
				box(pivot,b.size,Vector3(0,-b.size.y/2,0),color,"cloth")
				limbs.append(pivot)
				if i == 3:
					# Only allocate a weapon mesh if this actor ever equips one.
					for frame in frames:
						if bool(frame.actors[j].get("sword", false)):
							sword = combat_rig.make_sword(visuals, pivot, b.size.y)
							break
			else:
				var surface := "skin" if i == 0 else ("wood" if i == 6 else "cloth")
				box(actor,b.size,b.center,color,surface)
		visuals.add_face(actor, blocks[0])
		rigs.append(limbs)
		swords.append(sword)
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
