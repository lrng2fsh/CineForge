extends SceneTree
# Headless character factory smoke test. Requires the staged native extension.

func _initialize():
	call_deferred("_run")

func _fail(code: int, message: String):
	push_error(message)
	quit(code)

func _same_block(a: Dictionary, b: Dictionary) -> bool:
	return str(a["role"]) == str(b["role"]) and str(a["attach"]) == str(b["attach"]) \
		and (a["center"] as Vector3).distance_to(b["center"]) < 0.0001 \
		and (a["size"] as Vector3).distance_to(b["size"]) < 0.0001 \
		and (a["color"] as Color).is_equal_approx(b["color"])

func _run():
	if not ClassDB.class_exists("CineForgeBridge"):
		_fail(1, "CineForgeBridge native extension is not loaded")
		return
	var bridge = ClassDB.instantiate("CineForgeBridge")
	if bridge == null:
		_fail(1, "CineForgeBridge could not be instantiated")
		return
	# Base recipe stays exactly seven blocks in the legacy order.
	var base: Array = bridge.character_asset({})
	var expected_base := ["head", "torso", "left_arm", "right_arm", "left_leg", "right_leg", "hair"]
	if base.size() != 7:
		_fail(2, "Default character recipe did not return seven base blocks")
		return
	for i in expected_base.size():
		if str(base[i].role) != expected_base[i]:
			_fail(2, "Default character block order changed: " + str(base[i].role))
			return
	# Full recipe with metadata and every supported accessory.
	var full := {
		"skin": [0.7, 0.52, 0.4], "shirt": [0.25, 0.4, 0.65],
		"pants": [0.22, 0.22, 0.28], "hair": [0.12, 0.09, 0.06],
		"build": 1.1, "height": 1.86, "role": "guardian", "voice": "deep",
		"accessories": ["hat", "scarf", "backpack", "shoulder_pads"]
	}
	var blocks: Array = bridge.character_asset(full)
	if blocks.size() != 13:
		_fail(3, "Full character recipe expected 13 blocks, got " + str(blocks.size()))
		return
	var expected_extra := ["hat_brim", "hat_crown", "scarf", "backpack", "shoulder_pad_left", "shoulder_pad_right"]
	var expected_attach := ["head", "head", "torso", "torso", "torso", "torso"]
	for i in expected_extra.size():
		var block: Dictionary = blocks[7 + i]
		if str(block.role) != expected_extra[i] or str(block.attach) != expected_attach[i]:
			_fail(3, "Accessory role or pivot mapping wrong: " + str(block.role) + "/" + str(block.attach))
			return
		if (block.size as Vector3).length() <= 0.0 or (block.color as Color).r < 0.0:
			_fail(3, "Accessory geometry or color invalid")
			return
	if (blocks[0].size as Vector3).y <= (base[0].size as Vector3).y:
		_fail(4, "Height variation did not scale the head block")
		return
	var again: Array = bridge.character_asset(full)
	if again.size() != blocks.size():
		_fail(4, "Character asset call is nondeterministic")
		return
	for i in blocks.size():
		if not _same_block(blocks[i], again[i]):
			_fail(4, "Character asset geometry is nondeterministic")
			return
	# Duplicate accessories are normalized in recipe order.
	var deduped: Array = bridge.character_asset({"accessories": ["scarf", "scarf", "hat"]})
	if deduped.size() != 10 or str(deduped[7].role) != "scarf" or str(deduped[8].role) != "hat_brim":
		_fail(5, "Duplicate accessories were not normalized deterministically")
		return
	# Strict bridge validation rejects malformed or unsupported recipes.
	var digest := "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
	var invalid := [
		{"accessories": ["cape"]},
		{"accessories": "hat"},
		{"accessories": ["hat", 7]},
		{"accessories": ["hat", "hat", "hat", "hat", "hat", "hat", "hat", "hat", "hat"]},
		{"voice": "robot"},
		{"role": "Guardian"},
		{"height": 0.4},
		{"height": "tall"},
		{"height": NAN},
		{"build": 1.5},
		{"skin": [2.0, 0, 0]},
		{"skin": [0.1, 0.2]},
		{"skin": "red"},
		{"asset_ref": "assets/hero.glb", "asset_sha256": digest},
		{"asset_ref": "../hero.glb", "asset_sha256": digest},
		{"asset_sha256": digest},
		{"unexpected_field": true}
	]
	for i in invalid.size():
		if not bridge.character_asset(invalid[i]).is_empty():
			_fail(6, "Invalid recipe accepted by bridge at index " + str(i))
			return
	# Role contracts are exposed to the adapter and enforced in compile_scene.
	var guardian_contract: Dictionary = bridge.role_contract("guardian")
	if guardian_contract.is_empty() or absf(float(guardian_contract.get("head_yaw_limit", 0.0)) - 0.8) > 0.0001 \
		or absf(float(guardian_contract.get("torso_pitch_limit", 0.0)) - 0.15) > 0.0001 \
		or not bool(guardian_contract.get("expressions", false)) or not bridge.role_contract("Guardian").is_empty():
		_fail(10, "Role contract lookup or validation failed")
		return
	var scene_doc := {
		"appearances": {"g": {"role": "guardian"}},
		"world": {"biome": "forest"},
		"version": 1, "fps": 30, "ticks": 30,
		"actors": [{"id": "g", "start": [0, 0, 0]}, {"id": "t", "start": [1.0, 0, 0]}],
		"actions": [{"kind": "gaze", "actor": "g", "begin": 0, "end": 30, "destination": [0, 0, 0], "target": "t"}],
		"shots": [{"begin": 0, "end": 31, "kind": "wide", "blend": 0}],
		"dialogue": []
	}
	var scene_frames: Array = bridge.compile_scene(scene_doc)
	if scene_frames.size() != 31:
		_fail(11, "Role-aware compile_scene failed")
		return
	var scene_sample: Dictionary = scene_frames[10]["actors"][0]
	if str(scene_sample.get("role", "")) != "guardian" \
		or absf(float(scene_sample["pose"]["head_yaw"]) - 0.8) > 0.001 \
		or absf(float(scene_sample["pose"]["gaze_x"]) - 1.0) > 0.001:
		_fail(11, "compile_scene did not enforce guardian head limits")
		return
	var bad_scene: Dictionary = scene_doc.duplicate(true)
	bad_scene["appearances"]["g"]["role"] = "Guardian"
	if not bridge.compile_scene(bad_scene).is_empty():
		_fail(12, "compile_scene accepted an invalid role in appearances")
		return
	# Actual actor construction attaches accessories to the head or torso root.
	var builder = preload("res://main.gd").new()
	var stage := Node3D.new()
	root.add_child(stage)
	var actor := Node3D.new()
	stage.add_child(actor)
	actor.set_meta("role", "guardian")
	actor.set_meta("role_contract", guardian_contract)
	var built: Dictionary = builder.build_actor_visuals(actor, blocks, [], 0)
	if built.is_empty():
		builder.free()
		_fail(7, "Character builder rejected a valid recipe")
		return
	var head_pivot: Node3D = built["head_pivot"]
	if head_pivot == null:
		builder.free()
		_fail(7, "Character builder did not create the head pivot")
		return
	var accessories: Array = built["accessories"]
	if accessories.size() != 6:
		builder.free()
		_fail(7, "Character builder did not attach all accessory blocks")
		return
	var hat_node: Node3D = null
	var torso_node: Node3D = null
	for entry in accessories:
		var node: Node3D = entry["node"]
		var role: String = str(entry["role"])
		if role.begins_with("hat_"):
			if node.get_parent() != head_pivot:
				builder.free()
				_fail(8, "Hat accessory is not attached to the head pivot")
				return
			if hat_node == null:
				hat_node = node
		else:
			if node.get_parent() != actor:
				builder.free()
				_fail(8, "Torso accessory is not attached to the actor torso root")
				return
			if torso_node == null:
				torso_node = node
	if hat_node == null or torso_node == null:
		builder.free()
		_fail(8, "Missing accessory nodes after construction")
		return
	# Head rotation moves hat geometry but leaves torso accessories fixed.
	var hat_before: Vector3 = hat_node.global_position
	var torso_before: Vector3 = torso_node.global_position
	head_pivot.rotation = Vector3(0.2, 0.5, 0.0)
	if hat_node.global_position.distance_to(hat_before) < 0.01:
		builder.free()
		_fail(9, "Hat did not follow the head pivot")
		return
	if torso_node.global_position.distance_to(torso_before) > 0.001:
		builder.free()
		_fail(9, "Torso accessory moved with the head pivot")
		return
	# Godot pose mapping applies the role contract but preserves downed defeat poses.
	var combat = preload("res://combat_rig.gd").new()
	var contract_sample := {"position": Vector3.ZERO, "yaw": 0.0, "attachment": "none", "downed": false,
		"pose": {"head_yaw": 1.1, "head_pitch": 0.6, "head_roll": 0.5, "torso_pitch": 0.4}}
	combat.apply(actor, built["limbs"], null, contract_sample)
	if absf(head_pivot.rotation.y - 0.8) > 0.001 or absf(head_pivot.rotation.x - 0.5) > 0.001 \
		or absf(head_pivot.rotation.z - 0.4) > 0.001 or absf(actor.rotation.x - 0.15) > 0.001:
		builder.free()
		_fail(13, "Godot rig did not enforce guardian role limits")
		return
	contract_sample["downed"] = true
	contract_sample["pose"]["torso_pitch"] = 1.35
	combat.apply(actor, built["limbs"], null, contract_sample)
	if absf(actor.rotation.x - 1.35) > 0.001 or absf(head_pivot.rotation.y - 0.8) > 0.001:
		builder.free()
		_fail(14, "Godot rig did not preserve downed torso or clamp head")
		return
	# main.gd owns a not-yet-added Camera3D and dialogue Node; release them before leaving the tree.
	var builder_camera = builder.get("camera")
	if builder_camera != null:
		builder_camera.free()
	var builder_dialogue = builder.get("dialogue")
	if builder_dialogue != null:
		builder_dialogue.free()
	builder.free()
	print("CineForge character factory smoke passed")
	quit()
