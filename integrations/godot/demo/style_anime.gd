extends RefCounted
## Original cel-shaded cartoon-anime style provider. Shares the semantic rig
## contract with voxel/low-poly/cartoon providers: limb pivots, hand sockets,
## head pivot, face rig metadata, role contracts and authorized imports are
## consumed unchanged by combat_rig.gd/dialogue.gd. Adds toon lighting shader,
## dark inverted-hull outlines, larger anime eyes and styled hair bangs.

var materials: Dictionary = {}
var toon_shader: Shader = preload("res://anime_toon.gdshader")
var outline_material: StandardMaterial3D = null

func _anime_material(color: Color, surface: String, visuals, texture: Texture2D = null) -> ShaderMaterial:
	var key := surface + ":" + str(color) + (":imported:" + str(texture.get_instance_id()) if texture != null else "")
	if materials.has(key):
		return materials[key]
	var mat := ShaderMaterial.new()
	mat.shader = toon_shader
	mat.set_shader_parameter("albedo_color", color)
	var map: Texture2D = texture
	if map == null and surface != "solid":
		var base: StandardMaterial3D = visuals.material(color, surface)
		map = base.albedo_texture
	if map != null:
		mat.set_shader_parameter("albedo_texture", map)
		mat.set_shader_parameter("use_texture", true)
	if outline_material == null:
		outline_material = StandardMaterial3D.new()
		outline_material.albedo_color = Color(0.055, 0.045, 0.075)
		outline_material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		outline_material.cull_mode = BaseMaterial3D.CULL_FRONT
		outline_material.set("grow", true)
		outline_material.set("grow_amount", 0.024)
	mat.next_pass = outline_material
	materials[key] = mat
	return mat

func _mesh(parent: Node3D, mesh: Mesh, position: Vector3, color: Color, surface: String, visuals, texture: Texture2D = null, scale: Vector3 = Vector3.ONE) -> MeshInstance3D:
	var instance := MeshInstance3D.new()
	instance.mesh = mesh
	instance.position = position
	instance.scale = scale
	instance.material_override = _anime_material(color, surface, visuals, texture)
	parent.add_child(instance)
	return instance

func make_box(parent: Node3D, size: Vector3, center: Vector3, color: Color, surface: String, visuals, imported_texture: Texture2D = null) -> MeshInstance3D:
	var box := BoxMesh.new()
	box.size = size
	return _mesh(parent, box, center, color, surface, visuals, imported_texture)

func _cone(radius: float, height: float, segments: int) -> CylinderMesh:
	var mesh := CylinderMesh.new()
	mesh.top_radius = 0.0
	mesh.bottom_radius = radius
	mesh.height = height
	mesh.radial_segments = segments
	mesh.rings = 1
	return mesh

func _anime_face(head_pivot: Node3D, head_rig: Dictionary, visuals) -> Node3D:
	var face = visuals.add_face(head_pivot, head_rig)
	var rig: Dictionary = face.get_meta("face_rig")
	for eye in rig["eye_whites"]:
		var base: Vector3 = eye.get_meta("base_scale")
		base = Vector3(base.x * 1.42, base.y * 1.46, base.z)
		eye.set_meta("base_scale", base)
		eye.scale = base
	for pupil in rig["pupils"]:
		var pbase: Vector3 = pupil.get_meta("base_scale")
		pbase = Vector3(pbase.x * 1.18, pbase.y * 1.22, pbase.z)
		pupil.set_meta("base_scale", pbase)
		pupil.scale = pbase
	for brow in rig["brows"]:
		var bbase: Vector3 = brow.get_meta("base_scale")
		bbase = Vector3(bbase.x * 1.18, bbase.y * 0.88, bbase.z)
		brow.set_meta("base_scale", bbase)
		brow.scale = bbase
	return face

func _sphere(radius: float, height: float, segments: int, rings: int) -> SphereMesh:
	var mesh := SphereMesh.new()
	mesh.radius = radius
	mesh.height = height
	mesh.radial_segments = segments
	mesh.rings = rings
	return mesh

func _capsule(radius: float, height: float, segments: int, rings: int) -> CapsuleMesh:
	var mesh := CapsuleMesh.new()
	mesh.radius = radius
	mesh.height = height
	mesh.radial_segments = segments
	mesh.rings = rings
	return mesh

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
			var local_center := center - head_pivot.position
			var head_mesh := _mesh(head_pivot, _sphere(size.x * 0.5, size.y, 16, 8), local_center, color, "skin", visuals, null, Vector3(1.0, 1.0, size.z / size.x))
			head_mesh.set_meta("character_role", role)
			# Keep the shared face rig just outside the smooth head surface.
			head_rig = {"center": local_center, "size": Vector3(size.x, size.y, size.z * 0.88)}
		elif role == "hair":
			if head_pivot == null:
				return {}
			var hair_radius: float = maxf(size.x, size.z) * 0.52
			var local_hair := center - head_pivot.position
			var hair_mesh := _mesh(head_pivot, _sphere(hair_radius, maxf(size.y * 1.6, hair_radius * 0.7), 16, 6), local_hair, color, "wood", visuals, null, Vector3(1.0, 1.0, size.z / maxf(size.x, size.z)))
			hair_mesh.set_meta("character_role", role)
			# Anime bangs and a top ahoge spike.
			_mesh(head_pivot, _capsule(hair_radius * 0.26, hair_radius * 0.95, 8, 3), local_hair + Vector3(-hair_radius * 0.48, -hair_radius * 0.10, hair_radius * 0.72), color, "wood", visuals, null, Vector3(1.0, 1.0, 0.7))
			_mesh(head_pivot, _capsule(hair_radius * 0.26, hair_radius * 0.95, 8, 3), local_hair + Vector3(hair_radius * 0.48, -hair_radius * 0.10, hair_radius * 0.72), color, "wood", visuals, null, Vector3(1.0, 1.0, 0.7))
			_mesh(head_pivot, _cone(hair_radius * 0.18, hair_radius * 0.72, 5), local_hair + Vector3(0.0, hair_radius * 1.02, -hair_radius * 0.10), color, "wood", visuals)
		elif role == "torso":
			var depth_scale := size.z / size.x
			var torso_mesh := _mesh(actor, _capsule(size.x * 0.34, size.y, 12, 4), center, Color.WHITE if imported_texture != null else color, "cloth", visuals, imported_texture, Vector3(1.0, 1.0, depth_scale))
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
			var depth_scale := size.z / size.x
			var radius_scale := 0.30 if role.ends_with("arm") else 0.34
			var limb_mesh := _mesh(pivot, _capsule(size.x * radius_scale, size.y, 10, 3), Vector3(0, -size.y / 2.0, 0), color, "cloth", visuals, null, Vector3(1.0, 1.0, depth_scale))
			limb_mesh.set_meta("character_role", role)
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
		var face = _anime_face(head_pivot, head_rig, visuals)
		actor.set_meta("head_pivot", head_pivot)
		actor.set_meta("face_rig", face.get_meta("face_rig"))
		actor.set_meta("face_root", face)
		actor.set_meta("face_mouth", head_pivot.get_meta("face_mouth"))
	return {"limbs": limbs, "sword": sword, "head_pivot": head_pivot, "skin_color": skin_color, "accessories": accessories}

func add_prop(parent: Node3D, p: Dictionary, visuals) -> void:
	var pos: Vector3 = p.position
	var scale_factor: float = p.scale
	if p.kind == 0:
		_mesh(parent, _capsule(0.11, 1.4, 10, 3), pos + Vector3(0, 0.7, 0) * scale_factor, Color(0.48, 0.31, 0.17), "wood", visuals, null, Vector3(scale_factor, scale_factor, scale_factor))
		_mesh(parent, _sphere(0.72, 1.25, 12, 6), pos + Vector3(0, 1.85, 0) * scale_factor, Color(0.31, 0.59, 0.25), "leaf", visuals, null, Vector3(scale_factor, scale_factor, scale_factor))
		_mesh(parent, _sphere(0.52, 0.95, 12, 6), pos + Vector3(0.25, 2.45, 0.10) * scale_factor, Color(0.42, 0.68, 0.29), "leaf", visuals, null, Vector3(scale_factor, scale_factor, scale_factor))
		_mesh(parent, _sphere(0.42, 0.80, 12, 6), pos + Vector3(-0.28, 2.30, -0.12) * scale_factor, Color(0.37, 0.63, 0.27), "leaf", visuals, null, Vector3(scale_factor, scale_factor, scale_factor))
	else:
		var rock := _mesh(parent, _sphere(0.48, 0.62, 14, 7), pos + Vector3(0, 0.28, 0) * scale_factor, Color(0.51, 0.56, 0.59), "stone", visuals)
		rock.scale = Vector3(0.95 * scale_factor, 0.75 * scale_factor, 0.85 * scale_factor)
