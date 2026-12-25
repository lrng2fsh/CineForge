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
	# Capability discovery exposes planner actions/limits without loading arbitrary code.
	var capabilities: Dictionary = bridge.capability_manifest()
	if str(capabilities.get("schema", "")) != "cineforge.capabilities.v1" \
		or str(capabilities.get("story_schema", "")) != "cineforge.story.v1" \
		or int(capabilities.get("max_actors", 0)) != 8 \
		or "move" not in capabilities.get("actions", []) or "strike" not in capabilities.get("actions", []) \
		or "desert" not in capabilities.get("biomes", []) or "rain" not in capabilities.get("weather", []) \
		or "voxel" not in capabilities.get("visual_styles", []) or "lowpoly" not in capabilities.get("visual_styles", []) \
		or "cartoon" not in capabilities.get("visual_styles", []) \
		or (capabilities.get("creatures", []) as Array).is_empty() \
		or (capabilities.get("grammar_examples", []) as Array).is_empty():
		_fail(25, "Capability manifest discovery failed")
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
	# Owned objects start in an actor's hand and follow that actor across ticks.
	var object_scene := {
		"version": 1, "fps": 30, "ticks": 30,
		"actors": [{"id": "a", "start": [0, 0, 0]}],
		"objects": [{"id": "box", "position": [0.15, 0, 0], "owner": "a"}],
		"actions": [{"kind": "move", "actor": "a", "begin": 0, "end": 30, "destination": [2, 0, 0]}]
	}
	var carried_frames: Array = bridge.compile_scene(object_scene)
	if carried_frames.size() != 31 or str(carried_frames[0]["objects"][0]["owner"]) != "a" \
		or str(carried_frames[30]["objects"][0]["owner"]) != "a" \
		or (carried_frames[30]["objects"][0]["position"] as Vector3).distance_to(carried_frames[0]["objects"][0]["position"]) < 0.5:
		_fail(18, "Owned object did not follow its actor")
		return
	var dropped_scene: Dictionary = object_scene.duplicate(true)
	dropped_scene["objects"][0].erase("owner")
	dropped_scene["objects"][0]["position"] = [0.15, 0, 0]
	dropped_scene["object_events"] = [
		{"tick": 0, "kind": "pickup", "object": "box", "actor": "a"},
		{"tick": 30, "kind": "drop", "object": "box", "actor": "a"}
	]
	var dropped_frames: Array = bridge.compile_scene(dropped_scene)
	if dropped_frames.size() != 31 or str(dropped_frames[30]["objects"][0]["owner"]) != "" \
		or absf(float(dropped_frames[30]["objects"][0]["position"].x) - 2.0) > 0.01:
		_fail(19, "Dropped object did not restore world position")
		return
	var presence_scene := {
		"version": 1, "fps": 30, "ticks": 30,
		"actors": [{"id": "a", "start": [0, 0, 0]}],
		"actions": [
			{"kind": "enter", "actor": "a", "begin": 5, "end": 20, "destination": [0, 0, 0], "target": "left"},
			{"kind": "wave", "actor": "a", "begin": 20, "end": 30, "destination": [0, 0, 0]}
		]
	}
	var presence_frames: Array = bridge.compile_scene(presence_scene)
	if presence_frames.size() != 31 or bool(presence_frames[0]["actors"][0].get("visible", true)) \
		or not bool(presence_frames[10]["actors"][0].get("visible", false)) \
		or float(presence_frames[10]["actors"][0].get("presence_x", 0.0)) > -0.5 \
		or absf(float(presence_frames[20]["actors"][0].get("presence_x", 1.0))) > 0.001:
		_fail(20, "Presence visibility or entry slide metadata invalid")
		return
	# Editable shot framing overrides pass through the bridge and validate bounds.
	var shot_scene := {
		"version": 1, "fps": 30, "ticks": 30,
		"actors": [{"id": "a", "start": [0, 0, 0]}],
		"actions": [{"kind": "face", "actor": "a", "begin": 0, "end": 1, "destination": [0, 0, 0]}],
		"shots": [{"begin": 0, "end": 31, "kind": "close", "actor": "a", "blend": 0,
			"distance": 4.0, "height": 1.0, "side": -0.5}]
	}
	var shot_frames: Array = bridge.compile_scene(shot_scene)
	if shot_frames.size() != 31 or not (shot_frames[0]["camera"] as Vector3).is_equal_approx(Vector3(-2.0, 2.55, 4.0)) \
		or not (shot_frames[0]["target"] as Vector3).is_equal_approx(Vector3(0.0, 1.55, 0.0)):
		_fail(21, "Editable shot framing overrides were not applied")
		return
	var bad_shot: Dictionary = shot_scene.duplicate(true)
	bad_shot["shots"][0]["distance"] = 0.5
	if not bridge.compile_scene(bad_shot).is_empty():
		_fail(22, "Out-of-range shot framing was accepted")
		return
	var fade_scene := {
		"version": 1, "fps": 30, "ticks": 20,
		"actors": [{"id": "a", "start": [0, 0, 0]}], "actions": [],
		"fades": [
			{"begin": 0, "end": 5, "from": 1, "to": 0, "color": [0, 0, 0]},
			{"begin": 15, "end": 21, "from": 0, "to": 1, "color": [0.2, 0.1, 0.0]}
		]
	}
	var fade_frames: Array = bridge.compile_scene(fade_scene)
	if fade_frames.size() != 21 or absf(float(fade_frames[0].get("fade", 0.0)) - 1.0) > 0.001 \
		or float(fade_frames[4].get("fade", 1.0)) > 0.001 or float(fade_frames[5].get("fade", 1.0)) > 0.001 \
		or absf(float(fade_frames[20].get("fade", 0.0)) - 1.0) > 0.001 \
		or not (fade_frames[20].get("fade_color", Color(0, 0, 0)) as Color).is_equal_approx(Color(0.2, 0.1, 0.0)):
		_fail(23, "Fade timeline metadata invalid")
		return
	var bad_fade: Dictionary = fade_scene.duplicate(true)
	bad_fade["fades"][1]["begin"] = 4
	if not bridge.compile_scene(bad_fade).is_empty():
		_fail(24, "Overlapping fades were accepted")
		return
	# Actual actor construction attaches accessories to the head or torso root.
	var builder = preload("res://main.gd").new()
	var stage := Node3D.new()
	root.add_child(stage)
	# Local PNG/OBJ fixtures exercise the complete authorized-root bridge path.
	var import_recipe := {
		"texture": {
			"path": "factory-smoke/texture.png",
			"provenance": {"import_id": "smoke_texture", "source_type": "local_path",
				"validation_hash": "e42ede39f72a3a6d48b639b54d8b7e7a6d3e0c8c0dc4f431a3492053a6ade143",
				"license": "CC0-1.0", "author": "CineForge tests"}
		},
		"mesh": {
			"path": "factory-smoke/badge.obj",
			"provenance": {"import_id": "smoke_mesh", "source_type": "local_path",
			"validation_hash": "89d9a1e96486dbe4444cdd34402a19570d76836aa3f5e136aae2c6e95848ddca",
				"license": "CC0-1.0", "author": "CineForge tests"},
			"attach": "torso", "offset": [0.0, 1.0, 0.24], "scale": 1.0,
			"color": [1.0, 0.05, 0.85]
		}
	}
	var import_result: Dictionary = bridge.verify_character_imports(import_recipe)
	if not bool(import_result.get("ok", false)):
		_fail(15, "Authorized local PNG/OBJ imports were rejected: " + str(import_result.get("error", "unknown error")))
		return
	var imported: Dictionary = import_result.get("imports", {})
	var texture_data: Dictionary = imported.get("texture", {})
	var mesh_data: Dictionary = imported.get("mesh", {})
	if not bool(imported.get("has_texture", false)) or not bool(imported.get("has_mesh", false)) \
		or int(texture_data.get("width", 0)) != 16 or int(texture_data.get("height", 0)) != 16 \
		or str(texture_data.get("import_id", "")) != "smoke_texture" \
		or (mesh_data.get("indices", PackedInt32Array()) as PackedInt32Array).size() != 6 \
		or str(mesh_data.get("import_id", "")) != "smoke_mesh":
		_fail(15, "Verified import payload is incomplete or changed")
		return
	var rejected_imports := []
	var wrong_hash: Dictionary = import_recipe.duplicate(true)
	wrong_hash.texture.provenance.validation_hash = "0000000000000000000000000000000000000000000000000000000000000000"
	rejected_imports.append(wrong_hash)
	var traversal: Dictionary = import_recipe.duplicate(true)
	traversal.texture.path = "../texture.png"
	rejected_imports.append(traversal)
	var wrong_format: Dictionary = import_recipe.duplicate(true)
	wrong_format.mesh.path = "factory-smoke/badge.gltf"
	rejected_imports.append(wrong_format)
	var unknown_nested: Dictionary = import_recipe.duplicate(true)
	unknown_nested.texture.unreviewed = true
	rejected_imports.append(unknown_nested)
	for i in rejected_imports.size():
		var rejected: Dictionary = bridge.verify_character_imports(rejected_imports[i])
		if bool(rejected.get("ok", false)):
			_fail(16, "Invalid local asset import was accepted at case " + str(i))
			return
	var actor := Node3D.new()
	stage.add_child(actor)
	actor.set_meta("role", "guardian")
	actor.set_meta("role_contract", guardian_contract)
	var built: Dictionary = builder.build_actor_visuals(actor, blocks, [], 0)
	if built.is_empty():
		builder.free()
		_fail(7, "Character builder rejected a valid recipe")
		return
	var imported_actor := Node3D.new()
	stage.add_child(imported_actor)
	var imported_blocks: Array = bridge.character_asset(import_recipe)
	var imported_built: Dictionary = builder.build_actor_visuals(imported_actor, imported_blocks, [], 0, imported)
	if imported_built.is_empty():
		builder.free()
		_fail(17, "Renderer rejected verified PNG/OBJ import data")
		return
	var torso_texture_found := false
	for child in imported_actor.get_children():
		if child is MeshInstance3D and str(child.get_meta("character_role", "")) == "torso":
			torso_texture_found = child.material_override is StandardMaterial3D \
				and child.material_override.albedo_texture is Texture2D \
				and str(child.get_meta("asset_import_id", "")) == "smoke_texture" \
				and str(child.get_meta("asset_sha256", "")) == str(texture_data.get("sha256", "")) \
				and str(child.get_meta("asset_license", "")) == "CC0-1.0" \
				and str(child.get_meta("asset_author", "")) == "CineForge tests"
	var imported_nodes: Array = imported_built.get("accessories", [])
	var imported_mesh_found := false
	for item in imported_nodes:
		if str(item.get("role", "")) == "imported_mesh":
			var imported_node: MeshInstance3D = item.get("node")
			var mesh_arrays: Array = imported_node.mesh.surface_get_arrays(0) if imported_node.mesh != null else []
			var mesh_vertices: PackedVector3Array = mesh_arrays[Mesh.ARRAY_VERTEX] if mesh_arrays.size() > Mesh.ARRAY_VERTEX else PackedVector3Array()
			imported_mesh_found = imported_node.get_parent() == imported_actor \
				and imported_node.mesh != null and imported_node.mesh.get_surface_count() == 1 \
				and mesh_vertices.size() == 6 and imported_node.visible \
				and imported_node.position.is_equal_approx(Vector3(0.0, 1.0, 0.24)) \
				and str(imported_node.get_meta("asset_import_id", "")) == "smoke_mesh" \
				and str(imported_node.get_meta("asset_sha256", "")) == str(mesh_data.get("sha256", "")) \
				and str(imported_node.get_meta("asset_license", "")) == "CC0-1.0" \
				and str(imported_node.get_meta("asset_author", "")) == "CineForge tests"
	if not torso_texture_found or not imported_mesh_found:
		builder.free()
		_fail(17, "Verified import was not applied with provenance to the torso and declared pivot")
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
	# Low-poly provider shares the semantic rig/face/import contract with voxel style.
	var low_provider = preload("res://style_lowpoly.gd").new()
	var low_visuals = preload("res://visual_style.gd").new()
	var low_combat = preload("res://combat_rig.gd").new()
	var low_actor := Node3D.new()
	stage.add_child(low_actor)
	low_actor.set_meta("role", "guardian")
	low_actor.set_meta("role_contract", guardian_contract)
	var low_built: Dictionary = low_provider.build_actor_visuals(low_actor, blocks, [{"actors": [{"sword": true}]}], 0, imported, low_visuals, low_combat)
	if low_built.is_empty() or low_built["limbs"].size() != 4 or low_built["head_pivot"] == null or low_built["sword"] == null:
		builder.free()
		_fail(26, "Low-poly provider did not build the shared rig contract")
		return
	var low_torso_ok := false
	for child in low_actor.get_children():
		if child is MeshInstance3D and str(child.get_meta("character_role", "")) == "torso":
			low_torso_ok = child.mesh is CylinderMesh and child.material_override is StandardMaterial3D \
				and child.material_override.albedo_texture is Texture2D \
				and str(child.get_meta("asset_license", "")) == "CC0-1.0"
	var low_head_mesh = low_built["head_pivot"].get_child(0)
	if not low_torso_ok or not (low_head_mesh is MeshInstance3D and low_head_mesh.mesh is SphereMesh):
		builder.free()
		_fail(26, "Low-poly provider did not apply faceted meshes or authorized texture metadata")
		return
	var low_rig: Dictionary = low_actor.get_meta("rig_map", {})
	if not low_rig.has("left_hand") or not low_rig.has("right_hand") or low_built["sword"].get_parent() != low_rig["right_hand"]:
		builder.free()
		_fail(27, "Low-poly provider did not register shared hand sockets/attachment")
		return
	low_combat.apply(low_actor, low_built["limbs"], low_built["sword"], contract_sample)
	if absf(low_built["head_pivot"].rotation.y - 0.8) > 0.001 or absf(low_actor.rotation.x - 1.35) > 0.001:
		builder.free()
		_fail(28, "Low-poly rig did not consume shared role/pose contract")
		return
	# 3D cartoon provider shares the same semantic rig/import contract with rounded meshes.
	var cartoon_provider = preload("res://style_cartoon.gd").new()
	var cartoon_visuals = preload("res://visual_style.gd").new()
	var cartoon_combat = preload("res://combat_rig.gd").new()
	var cartoon_actor := Node3D.new()
	stage.add_child(cartoon_actor)
	cartoon_actor.set_meta("role", "guardian")
	cartoon_actor.set_meta("role_contract", guardian_contract)
	var cartoon_built: Dictionary = cartoon_provider.build_actor_visuals(cartoon_actor, blocks, [{"actors": [{"sword": true}]}], 0, imported, cartoon_visuals, cartoon_combat)
	if cartoon_built.is_empty() or cartoon_built["limbs"].size() != 4 or cartoon_built["head_pivot"] == null or cartoon_built["sword"] == null:
		builder.free()
		_fail(29, "Cartoon provider did not build the shared rig contract")
		return
	var cartoon_torso_ok := false
	for child in cartoon_actor.get_children():
		if child is MeshInstance3D and str(child.get_meta("character_role", "")) == "torso":
			cartoon_torso_ok = child.mesh is CapsuleMesh and child.material_override is StandardMaterial3D \
				and child.material_override.albedo_texture is Texture2D \
				and str(child.get_meta("asset_license", "")) == "CC0-1.0"
	var cartoon_head_mesh = cartoon_built["head_pivot"].get_child(0)
	if not cartoon_torso_ok or not (cartoon_head_mesh is MeshInstance3D and cartoon_head_mesh.mesh is SphereMesh and cartoon_head_mesh.mesh.radial_segments >= 16):
		builder.free()
		_fail(29, "Cartoon provider did not apply rounded meshes or authorized texture metadata")
		return
	var cartoon_rig: Dictionary = cartoon_actor.get_meta("rig_map", {})
	if not cartoon_rig.has("left_hand") or not cartoon_rig.has("right_hand") or cartoon_built["sword"].get_parent() != cartoon_rig["right_hand"]:
		builder.free()
		_fail(30, "Cartoon provider did not register shared hand sockets/attachment")
		return
	cartoon_combat.apply(cartoon_actor, cartoon_built["limbs"], cartoon_built["sword"], contract_sample)
	if absf(cartoon_built["head_pivot"].rotation.y - 0.8) > 0.001 or absf(cartoon_actor.rotation.x - 1.35) > 0.001:
		builder.free()
		_fail(31, "Cartoon rig did not consume shared role/pose contract")
		return
	# Style providers must not change camera or animation sampling for the same scene.
	var equivalence_base := {
		"version": 1, "fps": 30, "ticks": 24,
		"world": {"biome": "forest", "time": "day"},
		"appearances": {"a": {"role": "explorer"}, "b": {"role": "messenger"}},
		"actors": [{"id": "a", "start": [0, 0, 0], "sword": true}, {"id": "b", "start": [1.2, 0, 0.4]}],
		"actions": [
			{"kind": "move", "actor": "a", "begin": 0, "end": 24, "destination": [1.5, 0, 0]},
			{"kind": "wave", "actor": "b", "begin": 4, "end": 18, "destination": [1.2, 0, 0.4]}
		],
		"objects": [{"id": "gem", "position": [0.4, 0, -0.4]}],
		"shots": [{"begin": 0, "end": 25, "kind": "wide", "blend": 0}],
		"fades": [{"begin": 0, "end": 4, "from": 1, "to": 0, "color": [0, 0, 0]}]
	}
	var voxel_doc: Dictionary = equivalence_base.duplicate(true)
	voxel_doc["visual_style"] = "voxel"
	var lowpoly_doc: Dictionary = equivalence_base.duplicate(true)
	lowpoly_doc["visual_style"] = "lowpoly"
	var cartoon_doc: Dictionary = equivalence_base.duplicate(true)
	cartoon_doc["visual_style"] = "cartoon"
	var voxel_timeline: String = JSON.stringify(bridge.compile_scene(voxel_doc))
	var lowpoly_timeline: String = JSON.stringify(bridge.compile_scene(lowpoly_doc))
	var cartoon_timeline: String = JSON.stringify(bridge.compile_scene(cartoon_doc))
	if voxel_timeline.length() < 100 or voxel_timeline != lowpoly_timeline or lowpoly_timeline != cartoon_timeline:
		builder.free()
		_fail(32, "Style providers changed compiled camera/animation samples")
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
