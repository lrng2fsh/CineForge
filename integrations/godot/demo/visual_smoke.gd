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
	var rig = preload("res://combat_rig.gd").new()
	var limbs: Array[Node3D] = []
	for i in range(4):
		var limb := Node3D.new()
		actor.add_child(limb)
		limbs.append(limb)
	var sword: Node3D = rig.make_sword(style, limbs[1], 0.54)
	var sample := {"position": Vector3.ZERO, "yaw": 0.0, "gait": 0.0, "wave": 0.0, "sword": true, "swing": 0.9}
	rig.apply(actor, limbs, sword, sample)
	if not sword.visible or sword.get_child_count() != 4 or limbs[1].rotation.x > -1.0:
		push_error("Sword or attack pose failed")
		quit(7)
		return
	sample["sword"] = false
	sample["swing"] = 0.0
	sample["zombie"] = true
	rig.apply(actor, limbs, sword, sample)
	if sword.visible or limbs[0].rotation.x > -1.0 or limbs[1].rotation.x > -1.0:
		push_error("Zombie pose failed")
		quit(8)
		return
	sample["zombie"] = false
	sample["dodge"] = 1.0
	rig.apply(actor, limbs, sword, sample)
	if absf(actor.rotation.z) < 0.3 or actor.position.length() < 0.1:
		push_error("Dodge pose failed")
		quit(9)
		return
	sample["dodge"] = 0.0
	rig.apply(actor, limbs, sword, sample)
	if actor.position != Vector3.ZERO or absf(actor.rotation.z) > 0.001:
		push_error("Combat pose reset failed")
		quit(10)
		return
	# Generic semantic pose channels and absolute-state reset need no native DLL.
	var posed := {"position": Vector3(1, 0, 2), "yaw": 0.5, "sword": true, "attachment": "sword", "pose": {"yaw": 0.5, "root_x": 0.2, "root_y": 0.3, "torso_pitch": -0.1, "torso_roll": 0.2, "left_arm_pitch": -1.2, "right_arm_pitch": -0.9, "right_arm_roll": -0.3, "left_leg_pitch": 0.25, "right_leg_pitch": -0.25, "head_yaw": 0.4, "blink": 0.8}}
	rig.apply(actor, limbs, sword, posed)
	var expected := Vector3(1, 0, 2) + Basis(Vector3.UP, 0.5) * Vector3(0.2, 0.3, 0.0)
	if actor.position.distance_to(expected) > 0.0001 or absf(actor.rotation.y - 0.5) > 0.0001 or absf(limbs[0].rotation.x + 1.2) > 0.0001 or absf(limbs[1].rotation.z + 0.3) > 0.0001 or not sword.visible:
		push_error("Generic pose channel mapping failed")
		quit(13)
		return
	var neutral_sample := {"position": Vector3(1, 0, 2), "attachment": "none", "pose": {}}
	rig.apply(actor, limbs, sword, neutral_sample)
	if actor.position.distance_to(Vector3(1, 0, 2)) > 0.0001 or actor.rotation.length() > 0.0001 or limbs[0].rotation.length() > 0.0001 or limbs[1].rotation.length() > 0.0001 or sword.visible:
		push_error("Generic pose reset failed")
		quit(14)
		return
	var night_stage := Node3D.new()
	root.add_child(night_stage)
	var night: WorldEnvironment = style.add_lighting(night_stage, "night", false, true)
	if not night.environment.fog_enabled or night_stage.get_node("Sun").light_energy >= stage.get_node("Sun").light_energy:
		push_error("Night/fog lighting failed")
		quit(11)
		return
	var torch: OmniLight3D = style.add_torch_light(night_stage, {"position": Vector3(0,1.6,0), "color": Color.ORANGE, "energy": 1.6, "range": 5.0}, "night", false)
	if torch.light_energy < 1.0 or not style.material(Color.ORANGE, "flame").emission_enabled:
		push_error("Torch presentation failed")
		quit(12)
		return
	print("CineForge visual smoke passed")
	quit()
