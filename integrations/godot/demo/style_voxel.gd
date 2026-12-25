extends RefCounted
## Original voxel style provider. Shares the semantic rig contract with all providers:
## returns {limbs:[left_arm,right_arm,left_leg,right_leg], sword, head_pivot, skin_color, accessories}
## and registers hand sockets/faces consumed by combat_rig.gd and dialogue.gd.

func build_actor_visuals(actor: Node3D, blocks: Array, frames_list: Array, actor_index: int, imports: Dictionary, visuals, combat_rig) -> Dictionary:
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
			head_pivot = Node3D.new()
			head_pivot.name = "HeadPivot"
			actor.add_child(head_pivot)
			head_pivot.position = center + Vector3(0, -size.y / 2.0, 0)
			var head_mesh: MeshInstance3D = visuals.box(head_pivot, size, center - head_pivot.position, color, "skin")
			head_mesh.set_meta("character_role", role)
			head_rig = {"center": center - head_pivot.position, "size": size}
		elif role == "hair":
			if head_pivot == null:
				return {}
			var hair_mesh: MeshInstance3D = visuals.box(head_pivot, size, center - head_pivot.position, color, "wood")
			hair_mesh.set_meta("character_role", role)
		elif role == "torso":
			var torso_mesh: MeshInstance3D = visuals.box(actor, size, center, Color.WHITE if imported_texture != null else color, "cloth", imported_texture)
			torso_mesh.set_meta("character_role", role)
			var belt: MeshInstance3D = visuals.box(actor, Vector3(size.x * 1.04, size.y * 0.11, size.z * 1.06), center + Vector3(0, -size.y * 0.36, 0), _shade(color, 0.38), "solid")
			belt.set_meta("character_role", "belt")
			var collar: MeshInstance3D = visuals.box(actor, Vector3(size.x * 0.48, size.y * 0.075, size.z * 1.04), center + Vector3(0, size.y * 0.42, 0), _shade(color, 1.18), "cloth")
			collar.set_meta("character_role", "collar")
			if imported_texture != null:
				torso_mesh.set_meta("asset_import_id", str(imports.texture.get("import_id", "")))
				torso_mesh.set_meta("asset_sha256", str(imports.texture.get("sha256", "")))
				torso_mesh.set_meta("asset_license", str(imports.texture.get("license", "")))
				torso_mesh.set_meta("asset_author", str(imports.texture.get("author", "")))
		elif role in ["left_arm", "right_arm", "left_leg", "right_leg"]:
			var pivot := Node3D.new()
			actor.add_child(pivot)
			pivot.position = center + Vector3(0, size.y / 2.0, 0)
			var limb_mesh: MeshInstance3D = visuals.box(pivot, size, Vector3(0, -size.y / 2.0, 0), color, "cloth")
			limb_mesh.set_meta("character_role", role)
			if role.ends_with("leg"):
				var shoe: MeshInstance3D = visuals.box(pivot, Vector3(size.x * 1.05, size.y * 0.16, size.z * 1.12), Vector3(0, -size.y + size.y * 0.08, 0.01), _shade(color, 0.32), "solid")
				shoe.set_meta("character_role", "shoe")
			else:
				var cuff: MeshInstance3D = visuals.box(pivot, Vector3(size.x * 1.05, size.y * 0.10, size.z * 1.05), Vector3(0, -size.y * 0.84, 0), _shade(color, 1.16), "cloth")
				cuff.set_meta("character_role", "cuff")
			limbs.append(pivot)
			if role == "left_arm":
				combat_rig.register_rig_node(actor, "left_arm", pivot)
				combat_rig.register_hand(actor, pivot, size, visuals, skin_color, "left_hand")
			elif role == "right_arm":
				combat_rig.register_rig_node(actor, "right_arm", pivot)
				var hand: Node3D = combat_rig.register_hand(actor, pivot, size, visuals, skin_color, "right_hand")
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
				var head_accessory: MeshInstance3D = visuals.box(head_pivot, size, center - head_pivot.position, color, surface)
				head_accessory.set_meta("character_role", role)
				head_accessory.set_meta("attach", attach)
				accessories.append({"role": role, "attach": attach, "node": head_accessory})
			elif attach == "torso" or attach == "actor":
				var torso_accessory: MeshInstance3D = visuals.box(actor, size, center, color, surface)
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

func _shade(color: Color, factor: float) -> Color:
	return Color(clampf(color.r * factor, 0.0, 1.0), clampf(color.g * factor, 0.0, 1.0), clampf(color.b * factor, 0.0, 1.0))

func add_prop(parent: Node3D, p: Dictionary, visuals) -> void:
	var pos: Vector3 = p.position
	var scale_factor: float = p.scale
	if p.kind == 0:
		visuals.box(parent, Vector3(0.25, 1.4, 0.25) * scale_factor, pos + Vector3(0, 0.7, 0) * scale_factor, Color(0.48, 0.31, 0.17), "wood")
		visuals.box(parent, Vector3(1.2, 1.2, 1.2) * scale_factor, pos + Vector3(0, 1.7, 0) * scale_factor, Color(0.31, 0.59, 0.25), "leaf")
		visuals.box(parent, Vector3(0.8, 0.6, 0.8) * scale_factor, pos + Vector3(0, 2.4, 0) * scale_factor, Color(0.42, 0.68, 0.29), "leaf")
	else:
		visuals.box(parent, Vector3(0.8, 0.5, 0.7) * scale_factor, pos + Vector3(0, 0.25, 0) * scale_factor, Color(0.51, 0.56, 0.59), "stone")
