extends SceneTree
# Headless smoke test, no native extension required.
func _initialize():
	call_deferred("_run")

func _run():
	var style = preload("res://visual_style.gd").new()
	var image: Image = style.pattern("grass")
	var again: Image = style.pattern("grass")
	if image.get_size() != Vector2i(16, 16) or image.get_data() != again.get_data() or image.get_pixel(0, 0) == image.get_pixel(1, 0):
		push_error("Procedural texture is invalid or nondeterministic")
		quit(1)
		return
	var grass: StandardMaterial3D = style.material(Color.GREEN, "grass")
	if grass != style.material(Color.GREEN, "grass") or grass.albedo_texture == null or grass.texture_filter != BaseMaterial3D.TEXTURE_FILTER_NEAREST:
		push_error("Material cache or texture binding failed")
		quit(2)
		return
	var stage := Node3D.new()
	root.add_child(stage)
	var actor := Node3D.new()
	stage.add_child(actor)
	var head := {"center": Vector3(0, 1.53, 0), "size": Vector3(0.54, 0.54, 0.54)}
	var face: Node3D = style.add_face(actor, head)
	var anchor: Vector3 = actor.get_meta("mouth_anchor")
	if face.get_child_count() != 4 or anchor.z <= 0.27 or anchor.y >= 1.53:
		push_error("Face placement failed")
		quit(3)
		return
	var dialogue = preload("res://dialogue.gd").new()
	stage.add_child(dialogue)
	var doc := {"fps": 30, "ticks": 30, "dialogue_mode": "bubbles", "dialogue": [{"actor": "test", "begin": 0, "end": 15, "text": "Hello"}]}
	if not dialogue.configure(doc, [actor], [{"id": "test"}]):
		push_error("Dialogue configuration failed")
		quit(4)
		return
	dialogue.advance(5)
	if dialogue.heads["test"].position != anchor or not dialogue.bubbles["test"].visible:
		push_error("Dialogue face anchor or bubble failed")
		quit(5)
		return
	var world: WorldEnvironment = style.add_lighting(stage)
	if world.environment.background_mode != Environment.BG_SKY or world.environment.ambient_light_energy <= 0.0 or not stage.get_node("Sun").shadow_enabled:
		push_error("Lighting configuration failed")
		quit(6)
		return
	print("CineForge visual smoke passed")
	quit()
