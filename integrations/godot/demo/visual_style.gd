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
				"skin":
					shade = 0.93 + float(n) / 250.0
			img.set_pixel(x, y, Color(shade, shade, shade))
	return img

func material(color: Color, surface: String = "solid") -> StandardMaterial3D:
	var key := surface + ":" + str(color)
	if materials.has(key):
		return materials[key]
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.roughness = 1.0
	if surface != "solid":
		if not textures.has(surface):
			textures[surface] = ImageTexture.create_from_image(pattern(surface))
		mat.albedo_texture = textures[surface]
		mat.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
		if surface == "grass":
			mat.uv1_scale = Vector3(16, 16, 16)
	materials[key] = mat
	return mat

func box(parent: Node3D, size: Vector3, center: Vector3, color: Color, surface: String = "solid") -> MeshInstance3D:
	var instance := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = size
	instance.mesh = mesh
	instance.material_override = material(color, surface)
	parent.add_child(instance)
	instance.position = center
	return instance

func add_face(actor: Node3D, head: Dictionary) -> Node3D:
	# The native timeline defines local +Z as the forward direction.
	var center: Vector3 = head.center
	var size: Vector3 = head.size
	var face := Node3D.new()
	face.name = "CineForgeFace"
	actor.add_child(face)
	face.position = center + Vector3(0, 0, size.z * 0.5 + 0.012)
	for side in [-1.0, 1.0]:
		var x: float = side * size.x * 0.23
		var eye := box(face, Vector3(size.x * 0.20, size.y * 0.18, 0.012),
			Vector3(x, size.y * 0.12, 0), Color(0.96, 0.94, 0.83))
		eye.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var pupil := box(face, Vector3(size.x * 0.085, size.y * 0.14, 0.012),
			Vector3(x, size.y * 0.12, 0.012), Color(0.10, 0.16, 0.22))
		pupil.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	actor.set_meta("mouth_anchor", face.position + Vector3(0, -size.y * 0.22, 0))
	return face

func add_lighting(parent: Node3D) -> WorldEnvironment:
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
	return world
