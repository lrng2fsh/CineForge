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
	var head_pivot := Node3D.new()
	head_pivot.name = "HeadPivot"
	actor.add_child(head_pivot)
	head_pivot.position = Vector3(0, 1.26, 0)
	var head := {"center": Vector3(0, 0.27, 0), "size": Vector3(0.54, 0.54, 0.54)}
	var face: Node3D = style.add_face(head_pivot, head)
	var anchor: Vector3 = head_pivot.get_meta("mouth_anchor")
	if face.get_child_count() != 7 or face.get_parent() != head_pivot or anchor.z <= 0.27 or anchor.y >= 0.27:
		push_error("Anchored head/face placement failed")
		quit(3)
		return
	actor.set_meta("head_pivot", head_pivot)
	actor.set_meta("face_rig", face.get_meta("face_rig"))
	actor.set_meta("face_root", face)
	actor.set_meta("face_mouth", head_pivot.get_meta("face_mouth"))
	var dialogue = preload("res://dialogue.gd").new()
	stage.add_child(dialogue)
	var doc := {"fps": 30, "ticks": 30, "dialogue_mode": "bubbles", "appearances": {"test": {"voice": "deep"}}, "dialogue": [{"actor": "test", "begin": 0, "end": 15, "text": "Hello"}]}
	if not dialogue.configure(doc, [actor], [{"id": "test"}]):
		push_error("Dialogue configuration failed")
		quit(4)
		return
	dialogue.advance(5)
	var face_rig: Dictionary = actor.get_meta("face_rig")
	var face_mouth: Node3D = face_rig["mouth"]
	if dialogue.heads["test"] != face or dialogue.mouths["test"] != face_mouth or not dialogue.bubbles["test"].visible or face_mouth.scale.y <= 1.0 \
		or dialogue.lines[0].voice != "deep" or dialogue.players["test"].get_meta("voice_style", "") != "deep":
		push_error("Dialogue face anchor, speech mouth or bubble failed")
		quit(5)
		return
	# Dialogue bubbles are clamped inside the camera viewport for edge speakers.
	var clamp_camera := Camera3D.new()
	stage.add_child(clamp_camera)
	clamp_camera.position = Vector3(0, 1.7, 2.2)
	clamp_camera.look_at(Vector3(0, 1.1, 0))
	clamp_camera.current = true
	var edge_actor := Node3D.new()
	stage.add_child(edge_actor)
	edge_actor.position = Vector3(3.2, 0, 0)
	var edge_dialogue = preload("res://dialogue.gd").new()
	stage.add_child(edge_dialogue)
	if not edge_dialogue.configure({"fps": 30, "ticks": 30, "dialogue_mode": "bubbles", "dialogue": [{"actor": "edge", "begin": 0, "end": 20, "text": "This bubble starts outside the right frame edge"}]}, [edge_actor], [{"id": "edge"}]):
		push_error("Edge bubble configuration failed")
		quit(38)
		return
	edge_dialogue.advance(5)
	var edge_label: Label3D = edge_dialogue.bubbles["edge"]
	var base_edge_world: Vector3 = edge_actor.to_global(edge_label.position)
	edge_dialogue.clamp_bubbles(clamp_camera, Vector2(640, 360))
	var edge_bounds: Dictionary = edge_dialogue._bubble_bounds(edge_label, clamp_camera)
	if edge_label.global_position.is_equal_approx(base_edge_world) or bool(edge_bounds.get("behind", true)) \
		or float(edge_bounds.min_x) < 15.0 or float(edge_bounds.max_x) > 625.0 \
		or float(edge_bounds.min_y) < 15.0 or float(edge_bounds.max_y) > 345.0:
		push_error("Dialogue bubble was not clamped inside the viewport")
		quit(39)
		return
	var clamped_world: Vector3 = edge_label.global_position
	edge_dialogue.advance(6)
	edge_dialogue.clamp_bubbles(clamp_camera, Vector2(640, 360))
	if not edge_label.global_position.is_equal_approx(clamped_world):
		push_error("Bubble clamp state is unstable")
		quit(40)
		return
	# Optional speech modes stay valid and no-audio dialogue remains supported.
	for mode in ["both", "audio", "bubbles", "none"]:
		var mode_actor := Node3D.new()
		stage.add_child(mode_actor)
		var mode_dialogue = preload("res://dialogue.gd").new()
		stage.add_child(mode_dialogue)
		var mode_doc := {"fps": 30, "ticks": 30, "dialogue_mode": mode, "dialogue": [{"actor": "x", "begin": 0, "end": 10, "text": "Hi"}]}
		if not mode_dialogue.configure(mode_doc, [mode_actor], [{"id": "x"}]):
			push_error("Optional speech mode failed")
			quit(15)
			return
	var bad_dialogue = preload("res://dialogue.gd").new()
	stage.add_child(bad_dialogue)
	if bad_dialogue.configure({"fps": 30, "ticks": 30, "dialogue_mode": "invalid", "dialogue": []}, [actor], [{"id": "test"}]):
		push_error("Invalid speech mode accepted")
		quit(16)
		return
	var bad_voice_dialogue = preload("res://dialogue.gd").new()
	stage.add_child(bad_voice_dialogue)
	if bad_voice_dialogue.configure({"fps": 30, "ticks": 30, "dialogue_mode": "bubbles", "dialogue": [{"actor": "test", "begin": 0, "end": 10, "text": "Hi", "voice": "robot"}]}, [actor], [{"id": "test"}]):
		push_error("Unsupported dialogue voice style accepted")
		quit(17)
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
	var arm_size := Vector3(0.27, 0.54, 0.27)
	var hand: Node3D = rig.register_hand(actor, limbs[1], arm_size, style, Color(0.65, 0.45, 0.32), "right_hand")
	var sword: Node3D = rig.make_sword(style, hand, arm_size.y)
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
	var presence_sample := posed.duplicate(true)
	presence_sample["visible"] = false
	presence_sample["presence_x"] = -2.0
	rig.apply(actor, limbs, sword, presence_sample)
	if actor.visible or actor.position.distance_to(expected + Vector3(-2.0, 0.0, 0.0)) > 0.0001:
		push_error("Presence visibility or stage slide mapping failed")
		quit(25)
		return
	rig.apply(actor, limbs, sword, posed)
	if not actor.visible or actor.position.distance_to(expected) > 0.0001:
		push_error("Presence state did not reset")
		quit(26)
		return
	if sword.get_parent() != hand or hand.get_parent() != limbs[1] or sword.global_position.distance_to(hand.global_position) > 0.2:
		push_error("Hand attachment rig mapping failed")
		quit(22)
		return
	# Rotating the arm moves the hand socket and its attached sword together.
	var hand_before: Vector3 = hand.global_position
	var sword_before: Vector3 = sword.global_position
	var follow := posed.duplicate(true)
	follow["pose"]["right_arm_pitch"] = -1.5
	rig.apply(actor, limbs, sword, follow)
	if sword.get_parent() != hand or hand.global_position.distance_to(hand_before) < 0.05 or sword.global_position.distance_to(sword_before) < 0.05 or sword.global_position.distance_to(hand.global_position) > 0.2:
		push_error("Sword did not follow hand socket")
		quit(23)
		return
	# A stale/wrong parent is repaired through the attached actor's rig map.
	sword.reparent(actor, false)
	rig.apply(actor, limbs, sword, posed)
	if sword.get_parent() != hand or not sword.visible:
		push_error("Attachment rig reattachment failed")
		quit(24)
		return
	# Head pivot, face features, gaze/blink and expression channels, with speech
	# openness independent from expression.
	var eye0: MeshInstance3D = face_rig["eye_whites"][0]
	var pupil0: MeshInstance3D = face_rig["pupils"][0]
	var brow0: MeshInstance3D = face_rig["brows"][0]
	var brow_base: Vector3 = brow0.get_meta("base_pos")
	var face_sample := {"position": Vector3(1, 0, 2), "yaw": 0.0, "attachment": "none",
		"pose": {"head_yaw": 0.9, "head_pitch": 0.5, "head_roll": 0.4, "gaze_x": 1.0, "gaze_y": 1.0, "blink": 1.0, "happy": 1.0}}
	rig.apply(actor, limbs, sword, face_sample)
	if absf(head_pivot.rotation.x - 0.5) > 0.001 or absf(head_pivot.rotation.y - 0.9) > 0.001 or absf(head_pivot.rotation.z - 0.4) > 0.001:
		push_error("Head pose channel mapping failed")
		quit(17)
		return
	if eye0.scale.y > 0.25 or pupil0.visible or brow0.position.y <= brow_base.y or face_mouth.scale.x <= 1.05:
		push_error("Expression, blink or gaze mapping failed")
		quit(18)
		return
	var expression_width: float = face_mouth.scale.x
	dialogue.advance(5)
	if absf(face_mouth.scale.x - expression_width) > 0.001 or face_mouth.scale.y <= 1.0:
		push_error("Speech overwrote expression or did not open mouth")
		quit(19)
		return
	var clamped_sample := {"position": Vector3(1, 0, 2), "attachment": "none", "pose": {"head_yaw": 9.0, "head_pitch": -9.0, "head_roll": 9.0}}
	rig.apply(actor, limbs, sword, clamped_sample)
	if absf(head_pivot.rotation.y - 1.1) > 0.001 or absf(head_pivot.rotation.x + 0.6) > 0.001 or absf(head_pivot.rotation.z - 0.5) > 0.001:
		push_error("Head channel clamp failed")
		quit(20)
		return
	var neutral_sample := {"position": Vector3(1, 0, 2), "attachment": "none", "pose": {}}
	rig.apply(actor, limbs, sword, neutral_sample)
	dialogue.advance(20)
	if actor.position.distance_to(Vector3(1, 0, 2)) > 0.0001 or actor.rotation.length() > 0.0001 or limbs[0].rotation.length() > 0.0001 or limbs[1].rotation.length() > 0.0001 or sword.visible or sword.get_parent() != hand or sword.position.distance_to(sword.get_meta("grip_offset")) > 0.0001:
		push_error("Generic pose reset failed")
		quit(14)
		return
	if head_pivot.rotation.length() > 0.0001 or absf(eye0.scale.y - 1.0) > 0.001 or not pupil0.visible or brow0.position.distance_to(brow_base) > 0.0001 or absf(face_mouth.scale.x - 1.0) > 0.001 or absf(face_mouth.scale.y - 1.0) > 0.001 or dialogue.bubbles["test"].visible:
		push_error("Face, speech or expression reset failed")
		quit(21)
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
	if style.add_weather(night_stage, "clear", 42) != null:
		push_error("Clear weather created particles")
		quit(27)
		return
	var rain_fx: Node3D = style.add_weather(night_stage, "rain", 42)
	if rain_fx == null or rain_fx.get_child_count() != 48 \
		or (rain_fx.get_child(0) as MeshInstance3D).cast_shadow != GeometryInstance3D.SHADOW_CASTING_SETTING_OFF:
		push_error("Rain weather FX setup failed")
		quit(27)
		return
	style.update_weather(rain_fx, 12)
	var rain_first: Vector3 = (rain_fx.get_child(0) as Node3D).position
	style.update_weather(rain_fx, 12)
	if (rain_fx.get_child(0) as Node3D).position != rain_first:
		push_error("Rain weather FX is not deterministic")
		quit(28)
		return
	style.update_weather(rain_fx, 13)
	if (rain_fx.get_child(0) as Node3D).position == rain_first:
		push_error("Rain weather FX did not animate")
		quit(28)
		return
	var snow_fx: Node3D = style.add_weather(night_stage, "snow", 42)
	if snow_fx == null or snow_fx.get_child_count() != 36:
		push_error("Snow weather FX setup failed")
		quit(29)
		return
	var torch_fx: Node3D = style.add_torch_fx(night_stage, [{"position": Vector3(0, 1.6, 0)}], 42)
	if torch_fx == null or torch_fx.get_child_count() != 7 \
		or (torch_fx.get_child(0) as MeshInstance3D).cast_shadow != GeometryInstance3D.SHADOW_CASTING_SETTING_OFF:
		push_error("Torch fire/smoke FX setup failed")
		quit(30)
		return
	style.update_torch_fx(torch_fx, 5)
	var fx_first: Vector3 = (torch_fx.get_child(0) as Node3D).position
	style.update_torch_fx(torch_fx, 5)
	if (torch_fx.get_child(0) as Node3D).position != fx_first:
		push_error("Torch FX is not deterministic")
		quit(30)
		return
	style.update_torch_fx(torch_fx, 6)
	if (torch_fx.get_child(0) as Node3D).position == fx_first:
		push_error("Torch FX did not animate")
		quit(31)
		return
	var empty_torch_fx: Node3D = style.add_torch_fx(night_stage, [], 42)
	if empty_torch_fx == null or empty_torch_fx.get_child_count() != 0:
		push_error("Empty torch FX list failed")
		quit(32)
		return
	# Approximate visemes vary mouth shape while preserving expression base width.
	var vis_dialogue = preload("res://dialogue.gd").new()
	stage.add_child(vis_dialogue)
	var vis_doc := {"fps": 30, "ticks": 30, "dialogue_mode": "bubbles", "appearances": {"test": {}},
		"dialogue": [{"actor": "test", "begin": 0, "end": 10, "text": "Hi", "visemes": [0, 3, 4, 1, 2]}]}
	if not vis_dialogue.configure(vis_doc, [actor], [{"id": "test"}]):
		push_error("Viseme dialogue configuration failed")
		quit(33)
		return
	rig.apply(actor, limbs, sword, face_sample)
	var expr_width: float = face_mouth.scale.x
	vis_dialogue.advance(1)
	if face_mouth.scale.x <= expr_width * 1.05:
		push_error("Wide viseme did not widen mouth")
		quit(33)
		return
	vis_dialogue.advance(3)
	if absf(face_mouth.scale.x - expr_width * 0.86) > 0.001:
		push_error("Narrow viseme did not narrow mouth")
		quit(34)
		return
	vis_dialogue.advance(0)
	if absf(face_mouth.scale.x - expr_width) > 0.001:
		push_error("Closed viseme did not reset expression width")
		quit(34)
		return
	var bad_vis = preload("res://dialogue.gd").new()
	stage.add_child(bad_vis)
	if bad_vis.configure({"fps": 30, "ticks": 30, "dialogue_mode": "bubbles", "appearances": {},
		"dialogue": [{"actor": "test", "begin": 0, "end": 10, "text": "Hi", "visemes": [5]}]}, [actor], [{"id": "test"}]):
		push_error("Invalid viseme value accepted")
		quit(35)
		return
	# Low-poly style provider produces its own prop meshes while sharing materials.
	var low_style = preload("res://style_lowpoly.gd").new()
	var prop_holder := Node3D.new()
	root.add_child(prop_holder)
	low_style.add_prop(prop_holder, {"kind": 0, "position": Vector3.ZERO, "scale": 1.0}, style)
	low_style.add_prop(prop_holder, {"kind": 1, "position": Vector3(2, 0, 0), "scale": 1.0}, style)
	if prop_holder.get_child_count() != 4 or not (prop_holder.get_child(0) is MeshInstance3D and prop_holder.get_child(0).mesh is CylinderMesh) \
		or not (prop_holder.get_child(3) is MeshInstance3D and prop_holder.get_child(3).mesh is SphereMesh):
		push_error("Low-poly prop provider failed")
		quit(36)
		return
	# Cartoon style provider uses rounded meshes for the same props.
	var cartoon_style = preload("res://style_cartoon.gd").new()
	var cartoon_holder := Node3D.new()
	root.add_child(cartoon_holder)
	cartoon_style.add_prop(cartoon_holder, {"kind": 0, "position": Vector3.ZERO, "scale": 1.0}, style)
	cartoon_style.add_prop(cartoon_holder, {"kind": 1, "position": Vector3(2, 0, 0), "scale": 1.0}, style)
	if cartoon_holder.get_child_count() != 5 or not (cartoon_holder.get_child(0) is MeshInstance3D and cartoon_holder.get_child(0).mesh is CapsuleMesh) \
		or not (cartoon_holder.get_child(1) is MeshInstance3D and cartoon_holder.get_child(1).mesh is SphereMesh) \
		or not (cartoon_holder.get_child(4) is MeshInstance3D and cartoon_holder.get_child(4).mesh is SphereMesh):
		push_error("Cartoon prop provider failed")
		quit(37)
		return
	# Ambient environment details: deterministic bounded clouds, flowers,
	# animated stream ripples/ducks, birds, butterflies and night fireflies.
	var env_script = preload("res://environment_fx.gd").new()
	var env_parent := Node3D.new()
	root.add_child(env_parent)
	var forest_day := {"biome": "forest", "time": "day", "weather": "clear", "parts": []}
	var forest_env: Node3D = env_script.add_environment(env_parent, "voxel", forest_day, 42, style)
	if forest_env == null or int(forest_env.get_meta("cloud_count", 0)) != 8 or int(forest_env.get_meta("flower_count", 0)) != 24 \
		or int(forest_env.get_meta("bird_count", 0)) != 6 or int(forest_env.get_meta("butterfly_count", 0)) != 8 \
		or int(forest_env.get_meta("firefly_count", 0)) != 0 or int(forest_env.get_meta("ripple_count", 0)) != 0:
		push_error("Forest day environment detail counts failed")
		quit(41)
		return
	if env_parent.get_child_count() > 8:
		push_error("Unexpected environment parent child count")
		quit(41)
		return
	var mesh_count := 0
	for item in forest_env.get_children():
		for part in item.get_children():
			if part is MeshInstance3D:
				mesh_count += 1
				if part.cast_shadow != GeometryInstance3D.SHADOW_CASTING_SETTING_OFF:
					push_error("Environment detail casts shadows")
					quit(42)
					return
	if mesh_count < 100 or mesh_count > 180:
		push_error("Environment detail mesh count out of bounds: " + str(mesh_count))
		quit(42)
		return
	env_script.update_environment(forest_env, 12)
	var before_positions: Array = []
	for item in forest_env.get_children():
		before_positions.append(item.position)
	env_script.update_environment(forest_env, 12)
	var after_positions: Array = []
	for item in forest_env.get_children():
		after_positions.append(item.position)
	if before_positions != after_positions:
		push_error("Environment detail motion is not deterministic")
		quit(43)
		return
	env_script.update_environment(forest_env, 13)
	var moved := false
	for i in forest_env.get_child_count():
		if forest_env.get_child(i).position != before_positions[i]:
			moved = true
			break
	if not moved:
		push_error("Environment detail motion did not animate")
		quit(43)
		return
	var river_stage := {"biome": "river", "time": "dawn", "weather": "clear", "parts": [{"surface": "water", "position": Vector3(0, 0.025, -5.1), "size": Vector3(64, 0.05, 2.8)}]}
	var river_env: Node3D = env_script.add_environment(env_parent, "lowpoly", river_stage, 42, style)
	if int(river_env.get_meta("ripple_count", 0)) != 18 or int(river_env.get_meta("duck_count", 0)) != 3:
		push_error("River stream/duck detail counts failed")
		quit(44)
		return
	var night_stage_details := {"biome": "forest", "time": "night", "weather": "clear", "parts": []}
	var night_env: Node3D = env_script.add_environment(env_parent, "cartoon", night_stage_details, 42, style)
	if int(night_env.get_meta("firefly_count", 0)) != 12 or int(night_env.get_meta("butterfly_count", 0)) != 0 \
		or int(night_env.get_meta("cloud_count", 0)) != 8:
		push_error("Night environment detail counts failed")
		quit(45)
		return
	var near_camera := Camera3D.new()
	env_parent.add_child(near_camera)
	var firefly_node: Node3D = null
	for child in night_env.get_children():
		if str(child.get_meta("fx_kind", "")) == "firefly":
			firefly_node = child
			break
	if firefly_node == null:
		push_error("Missing firefly detail")
		quit(45)
		return
	near_camera.position = firefly_node.position
	env_script.update_environment(night_env, 10, near_camera)
	if firefly_node.visible:
		push_error("Near-camera insect detail was not culled")
		quit(45)
		return
	near_camera.position = Vector3(0, 30, 0)
	env_script.update_environment(night_env, 10, near_camera)
	if not firefly_node.visible:
		push_error("Distant insect detail stayed hidden")
		quit(45)
		return
	var interior_stage := {"biome": "interior", "time": "night", "weather": "clear", "parts": []}
	var interior_env: Node3D = env_script.add_environment(env_parent, "voxel", interior_stage, 42, style)
	if int(interior_env.get_meta("cloud_count", 0)) != 0 or int(interior_env.get_meta("flower_count", 0)) != 0 \
		or int(interior_env.get_meta("bird_count", 0)) != 0 or int(interior_env.get_meta("firefly_count", 0)) != 0:
		push_error("Interior environment details should be omitted")
		quit(46)
		return
	print("CineForge visual smoke passed")
	quit()
