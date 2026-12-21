extends RefCounted
## Original procedural voxel materials. No external art or renderer-specific
## post-processing; the Compatibility renderer remains the default.
var materials: Dictionary = {}
var textures: Dictionary = {}

func pattern(surface: String) -> Image:
	var img := Image.create(16, 16, false, Image.FORMAT_RGBA8)
	for y in range(16):
		for x in range(16):
			# Integer-coordinate hash; independent of global random state.
			var n: int = (x * 73 + y * 151 + x * y * 19 + 37) % 17
			var shade: float = 0.82 + float(n) / 100.0
			match surface:
				"grass":
					shade = 0.71 + float(n) / 60.0
				"leaf":
					shade = 0.69 + float(n) / 55.0
					if (x + 2 * y) % 7 == 0:
						shade *= 0.82
				"wood":
					shade = 0.78 + float((x * 7 + int(y / 4.0) * 3) % 9) / 45.0
					if x % 5 == 0:
						shade *= 0.76
				"stone":
					shade = 0.74 + float(n) / 65.0
				"cloth":
					shade = 0.86 + float(n) / 125.0
					if x == 0 or y == 0:
						shade *= 0.86
				"sand":
					shade = 0.82 + float(n) / 100.0
				"water":
					shade = 0.85 + float((x + y * 2) % 5) / 45.0
				"skin":
					shade = 0.93 + float(n) / 250.0
			img.set_pixel(x, y, Color(shade, shade, shade))
	return img

func material(color: Color, surface: String = "solid", imported_texture: Texture2D = null) -> StandardMaterial3D:
	var key := surface + ":" + str(color)
	if imported_texture != null:
		key += ":imported:" + str(imported_texture.get_instance_id())
	if materials.has(key):
		return materials[key]
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.roughness = 1.0
	if imported_texture != null:
		mat.albedo_texture = imported_texture
		mat.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	elif surface == "flame":
		mat.emission_enabled = true
		mat.emission = color
		mat.emission_energy_multiplier = 1.0
	elif surface != "solid":
		if not textures.has(surface):
			textures[surface] = ImageTexture.create_from_image(pattern(surface))
		mat.albedo_texture = textures[surface]
		mat.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
		if surface in ["grass", "water", "sand"]:
			mat.uv1_scale = Vector3(16, 16, 16)
	materials[key] = mat
	return mat

func box(parent: Node3D, size: Vector3, center: Vector3, color: Color, surface: String = "solid", imported_texture: Texture2D = null) -> MeshInstance3D:
	var instance := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = size
	instance.mesh = mesh
	instance.material_override = material(color, surface, imported_texture)
	parent.add_child(instance)
	instance.position = center
	return instance

func add_weather(parent: Node3D, weather: String, seed: int = 42) -> Node3D:
	if weather == "clear":
		return null
	var root := Node3D.new()
	root.name = "WeatherFX"
	root.set_meta("weather", weather)
	root.set_meta("weather_seed", seed)
	parent.add_child(root)
	var count := 48 if weather == "rain" else 36
	var color := Color(0.62, 0.76, 0.95) if weather == "rain" else Color(0.94, 0.96, 1.0)
	var box_size := Vector3(0.028, 0.55, 0.028) if weather == "rain" else Vector3(0.06, 0.06, 0.06)
	var mat := material(color, "solid")
	for i in count:
		var mesh := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = box_size
		mesh.mesh = box
		mesh.material_override = mat
		mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		if weather == "rain":
			mesh.rotation_degrees = Vector3(0.0, 0.0, -12.0)
		root.add_child(mesh)
	update_weather(root, 0)
	return root

func update_weather(root: Node3D, tick: int) -> void:
	if root == null:
		return
	var weather: String = str(root.get_meta("weather", "clear"))
	if weather == "clear":
		return
	var seed_value: int = int(root.get_meta("weather_seed", 42))
	var children: Array = root.get_children()
	for i in children.size():
		var node: Node3D = children[i]
		var x: float = -9.0 + 18.0 * float((i * 37 + seed_value * 11) % 101) / 100.0
		var z: float = -5.0 + 5.0 * float((i * 61 + seed_value * 3) % 97) / 96.0
		if weather == "rain":
			var rain_span: float = 7.8
			var y: float = 0.2 + fposmod(rain_span - (float(tick) * 0.72 + float(i % 9) * 0.61), rain_span)
			node.position = Vector3(x, y, z)
		else:
			var snow_span: float = 5.7
			var sy: float = 0.3 + fposmod(snow_span - (float(tick) * 0.16 + float(i % 7) * 0.47), snow_span)
			var sway: float = 0.22 * sin(float(tick) * 0.09 + float(i) * 0.7)
			node.position = Vector3(x + sway, sy, z)

func add_torch_fx(parent: Node3D, lights: Array, seed: int = 42) -> Node3D:
	var root := Node3D.new()
	root.name = "TorchFX"
	root.set_meta("fx_seed", seed)
	parent.add_child(root)
	if lights.is_empty():
		return root
	var ember_mat := material(Color(1.0, 0.58, 0.18), "flame")
	var smoke_mat := StandardMaterial3D.new()
	smoke_mat.albedo_color = Color(0.42, 0.42, 0.45, 0.55)
	smoke_mat.roughness = 1.0
	smoke_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	for li in lights.size():
		var spec: Dictionary = lights[li]
		var origin: Vector3 = spec.position
		for k in 4:
			var ember := MeshInstance3D.new()
			var box := BoxMesh.new()
			box.size = Vector3(0.055, 0.055, 0.055)
			ember.mesh = box
			ember.material_override = ember_mat
			ember.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			ember.set_meta("fx_kind", "ember")
			ember.set_meta("fx_origin", origin)
			ember.set_meta("fx_index", li * 4 + k)
			ember.set_meta("fx_phase", float((li * 17 + k * 29 + seed) % 100) / 100.0)
			root.add_child(ember)
		for k in 3:
			var puff := MeshInstance3D.new()
			var box := BoxMesh.new()
			box.size = Vector3(0.13, 0.13, 0.13)
			puff.mesh = box
			puff.material_override = smoke_mat
			puff.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			puff.set_meta("fx_kind", "smoke")
			puff.set_meta("fx_origin", origin)
			puff.set_meta("fx_index", li * 3 + k)
			puff.set_meta("fx_phase", float((li * 13 + k * 37 + seed * 3) % 100) / 100.0)
			root.add_child(puff)
	update_torch_fx(root, 0)
	return root

func update_torch_fx(root: Node3D, tick: int) -> void:
	if root == null:
		return
	for child in root.get_children():
		var node: Node3D = child
		var origin: Vector3 = node.get_meta("fx_origin", Vector3.ZERO)
		var kind: String = str(node.get_meta("fx_kind", ""))
		var phase: float = float(node.get_meta("fx_phase", 0.0))
		if kind == "ember":
			var u: float = fposmod(float(tick) * 0.045 + phase, 1.0)
			var spread: float = 0.12 + 0.20 * u
			var dx: float = sin(float(tick) * 0.15 + phase * 12.0) * spread
			var dz: float = cos(float(tick) * 0.13 + phase * 9.0) * spread
			node.position = origin + Vector3(dx, 0.15 + 1.1 * u, dz)
			var scale_factor: float = 1.0 - 0.6 * u
			node.scale = Vector3(scale_factor, scale_factor, scale_factor)
		else:
			var u: float = fposmod(float(tick) * 0.018 + phase, 1.0)
			var drift: float = 0.18 + 0.35 * u
			var dx: float = sin(float(tick) * 0.07 + phase * 8.0) * drift
			var dz: float = cos(float(tick) * 0.05 + phase * 6.0) * drift
			node.position = origin + Vector3(dx, 0.25 + 1.8 * u, dz)
			var scale_factor: float = 0.65 + 0.9 * u
			node.scale = Vector3(scale_factor, scale_factor, scale_factor)

func add_face(parent: Node3D, head: Dictionary) -> Node3D:
	# The native timeline defines local +Z as the forward direction. `parent` is
	# the head pivot so eyes, brows, mouth and hair stay anchored and rotate
	# together; `head.center` is local to that pivot.
	var center: Vector3 = head.center
	var size: Vector3 = head.size
	var face := Node3D.new()
	face.name = "CineForgeFace"
	parent.add_child(face)
	face.position = center + Vector3(0, 0, size.z * 0.5 + 0.012)
	var eye_y: float = size.y * 0.12
	var eye_w: float = size.x * 0.20
	var eye_h: float = size.y * 0.18
	var whites: Array = []
	var pupils: Array = []
	var brows: Array = []
	for side in [-1.0, 1.0]:
		var x: float = side * size.x * 0.23
		var eye := box(face, Vector3(eye_w, eye_h, 0.012),
			Vector3(x, eye_y, 0), Color(0.96, 0.94, 0.83))
		eye.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		eye.set_meta("base_pos", eye.position)
		eye.set_meta("base_scale", eye.scale)
		whites.append(eye)
		var pupil := box(face, Vector3(size.x * 0.085, size.y * 0.14, 0.012),
			Vector3(x, eye_y, 0.012), Color(0.10, 0.16, 0.22))
		pupil.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		pupil.set_meta("base_pos", pupil.position)
		pupil.set_meta("base_scale", pupil.scale)
		pupils.append(pupil)
		var brow := box(face, Vector3(size.x * 0.24, size.y * 0.055, 0.012),
			Vector3(x, eye_y + size.y * 0.17, 0.006), Color(0.12, 0.08, 0.05))
		brow.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		brow.set_meta("base_pos", brow.position)
		brow.set_meta("base_scale", brow.scale)
		brows.append(brow)
	var mouth := Node3D.new()
	mouth.name = "CineForgeMouth"
	face.add_child(mouth)
	mouth.position = Vector3(0, -size.y * 0.22, 0.016)
	var mouth_color := Color(0.12, 0.04, 0.04)
	var mouth_center := box(mouth, Vector3(size.x * 0.18, size.y * 0.050, 0.012), Vector3.ZERO, mouth_color)
	mouth_center.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var corners: Array = []
	for side in [-1.0, 1.0]:
		var corner := box(mouth, Vector3(size.x * 0.075, size.y * 0.040, 0.012),
			Vector3(side * size.x * 0.11, 0.0, 0.0), mouth_color)
		corner.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		corner.set_meta("base_pos", corner.position)
		corner.set_meta("base_scale", corner.scale)
		corners.append(corner)
	var rig := {
		"size": size,
		"eye_whites": whites,
		"pupils": pupils,
		"brows": brows,
		"mouth": mouth,
		"mouth_corners": corners,
	}
	face.set_meta("face_rig", rig)
	parent.set_meta("face_root", face)
	parent.set_meta("face_mouth", mouth)
	parent.set_meta("mouth_anchor", face.position + Vector3(0, -size.y * 0.22, 0))
	return face

func add_lighting(parent: Node3D, time: String = "day", indoor: bool = false, fog: bool = false) -> WorldEnvironment:
	var world := WorldEnvironment.new()
	var env := Environment.new()
	var sky := Sky.new()
	var sky_mat := ProceduralSkyMaterial.new()
	sky_mat.sky_top_color = Color(0.28, 0.53, 0.83)
	sky_mat.sky_horizon_color = Color(0.78, 0.87, 0.95)
	sky_mat.ground_horizon_color = Color(0.78, 0.87, 0.95)
	sky_mat.ground_bottom_color = Color(0.36, 0.47, 0.29)
	sky.sky_material = sky_mat
	env.sky = sky
	env.background_mode = Environment.BG_SKY
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.73, 0.82, 0.96)
	env.ambient_light_energy = 0.72
	env.ambient_light_sky_contribution = 0.0
	match time:
		"dawn":
			sky_mat.sky_top_color = Color(0.25, 0.44, 0.66)
			sky_mat.sky_horizon_color = Color(0.98, 0.68, 0.54)
			env.ambient_light_color = Color(0.81, 0.78, 0.90)
			env.ambient_light_energy = 0.58
		"dusk":
			sky_mat.sky_top_color = Color(0.22, 0.24, 0.48)
			sky_mat.sky_horizon_color = Color(0.99, 0.55, 0.30)
			env.ambient_light_color = Color(0.76, 0.73, 0.94)
			env.ambient_light_energy = 0.52
		"night":
			sky_mat.sky_top_color = Color(0.025, 0.045, 0.12)
			sky_mat.sky_horizon_color = Color(0.10, 0.15, 0.26)
			env.ambient_light_color = Color(0.44, 0.58, 0.93)
			env.ambient_light_energy = 0.42
	if time != "day":
		sky_mat.ground_horizon_color = sky_mat.sky_horizon_color
		sky_mat.ground_bottom_color = sky_mat.sky_top_color
	if indoor:
		env.ambient_light_color = Color(0.95, 0.79, 0.59)
		env.ambient_light_energy = 0.56
	if fog and not indoor:
		env.fog_enabled = true
		env.fog_light_color = sky_mat.sky_horizon_color
		env.fog_density = 0.018
	world.environment = env
	parent.add_child(world)
	var sun := DirectionalLight3D.new()
	sun.name = "Sun"
	parent.add_child(sun)
	sun.rotation_degrees = Vector3(-52, -35, 0)
	sun.light_color = Color(1.0, 0.90, 0.76)
	sun.light_energy = 1.15
	sun.shadow_enabled = true
	sun.shadow_blur = 1.6
	sun.directional_shadow_max_distance = 42.0
	var fill := DirectionalLight3D.new()
	fill.name = "Fill"
	parent.add_child(fill)
	fill.rotation_degrees = Vector3(-28, 145, 0)
	fill.light_color = Color(0.66, 0.81, 1.0)
	fill.light_energy = 0.28
	fill.shadow_enabled = false
	match time:
		"dawn":
			sun.rotation_degrees = Vector3(-18, -65, 0)
			sun.light_color = Color(1.0, 0.74, 0.52)
			sun.light_energy = 0.85
		"dusk":
			sun.rotation_degrees = Vector3(-16, 60, 0)
			sun.light_color = Color(1.0, 0.55, 0.29)
			sun.light_energy = 0.72
		"night":
			sun.rotation_degrees = Vector3(-32, 40, 0)
			sun.light_color = Color(0.47, 0.63, 1.0)
			sun.light_energy = 0.35
			fill.light_energy = 0.15
	if indoor:
		sun.light_energy = 0.42
		sun.light_color = Color(1.0, 0.78, 0.56)
	return world

func add_torch_light(parent: Node3D, spec: Dictionary, time: String, indoor: bool) -> OmniLight3D:
	var light := OmniLight3D.new()
	parent.add_child(light)
	light.position = spec.position
	light.light_color = spec.color
	light.light_energy = float(spec.energy) * (1.0 if indoor or time in ["night", "dusk"] else 0.25)
	light.omni_range = float(spec.range)
	light.shadow_enabled = false
	return light
