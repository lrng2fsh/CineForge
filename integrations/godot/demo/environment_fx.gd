extends RefCounted
## Original procedural ambient world details: clouds, flowers, animated water
## stream ripples, floating ducks, birds, butterflies and night fireflies.
## All motion is deterministic per tick/seed; counts and mesh sizes are bounded.
## Details are decorative only and never affect navigation or collision.

func _rand01(index: int, salt: int) -> float:
	var value: int = index * 73 + salt * 151 + index * index * 19 + 37
	return float(posmod(value, 997)) / 996.0

func _detail_mesh(parent: Node3D, style_name: String, shape: String, position: Vector3, size: Vector3, color: Color, surface: String, visuals) -> MeshInstance3D:
	var instance := MeshInstance3D.new()
	var mesh: Mesh
	if style_name == "voxel" or shape == "box":
		var box := BoxMesh.new()
		box.size = Vector3.ONE
		mesh = box
	elif shape == "cylinder":
		var cyl := CylinderMesh.new()
		cyl.top_radius = 0.5
		cyl.bottom_radius = 0.5 if style_name != "lowpoly" else 0.44
		cyl.height = 1.0
		cyl.radial_segments = 6 if style_name == "lowpoly" else 12
		cyl.rings = 1
		mesh = cyl
	elif shape == "capsule":
		var cap := CapsuleMesh.new()
		cap.radius = 0.5
		cap.height = 1.0
		cap.radial_segments = 8 if style_name == "lowpoly" else 12
		cap.rings = 2 if style_name == "lowpoly" else 3
		mesh = cap
	else:
		var sphere := SphereMesh.new()
		sphere.radius = 0.5
		sphere.height = 1.0
		sphere.radial_segments = 6 if style_name == "lowpoly" else 12
		sphere.rings = 3 if style_name == "lowpoly" else 6
		mesh = sphere
	instance.mesh = mesh
	instance.position = position
	instance.scale = size
	instance.material_override = visuals.material(color, surface)
	instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(instance)
	return instance

func _add_sky_bodies(root: Node3D, style_name: String, time: String, seed: int, visuals) -> void:
	var shape := "box" if style_name == "voxel" else "sphere"
	if time == "night":
		var moon := _detail_mesh(root, style_name, shape, Vector3(-13.0, 17.0, -25.0), Vector3(2.6, 2.6, 0.5) if style_name == "voxel" else Vector3(2.4, 2.4, 2.4), Color(0.84, 0.90, 1.0), "flame", visuals)
		moon.name = "Moon"
		moon.set_meta("fx_kind", "sky_body")
		for i in 20:
			var x: float = -26.0 + _rand01(i, seed + 211) * 52.0
			var y: float = 10.0 + _rand01(i + 37, seed + 211) * 16.0
			var z: float = -28.0 + _rand01(i + 71, seed + 211) * 12.0
			var size: float = 0.09 + _rand01(i + 103, seed + 211) * 0.09
			var star := _detail_mesh(root, style_name, shape, Vector3(x, y, z), Vector3(size, size, size), Color(0.86, 0.92, 1.0), "flame", visuals)
			star.name = "Star%d" % i
			star.set_meta("fx_kind", "sky_body")
		return
	var sun_pos := Vector3(15.0, 15.0, -25.0)
	var sun_color := Color(1.0, 0.92, 0.62)
	if time == "dawn":
		sun_pos = Vector3(-18.0, 11.0, -25.0)
		sun_color = Color(1.0, 0.78, 0.54)
	elif time == "dusk":
		sun_pos = Vector3(18.0, 10.0, -25.0)
		sun_color = Color(1.0, 0.66, 0.42)
	var sun := _detail_mesh(root, style_name, shape, sun_pos, Vector3(3.0, 3.0, 0.5) if style_name == "voxel" else Vector3(2.8, 2.8, 2.8), sun_color, "flame", visuals)
	sun.name = "SunDisc"
	sun.set_meta("fx_kind", "sky_body")

func _cloud_color(time: String, weather: String) -> Color:
	var color := Color(0.95, 0.97, 1.0)
	match time:
		"dawn": color = Color(1.0, 0.86, 0.79)
		"dusk": color = Color(1.0, 0.73, 0.62)
		"night": color = Color(0.34, 0.42, 0.60)
	if weather == "rain":
		color = color.lerp(Color(0.48, 0.52, 0.60), 0.45)
	elif weather == "snow":
		color = color.lerp(Color(0.82, 0.86, 0.92), 0.30)
	return color

func _add_clouds(root: Node3D, style_name: String, time: String, weather: String, seed: int, visuals) -> void:
	var color: Color = _cloud_color(time, weather)
	var shapes := ["sphere", "sphere", "sphere"]
	if style_name == "voxel":
		shapes = ["box", "box", "box"]
	for i in 8:
		var cloud := Node3D.new()
		cloud.name = "Cloud%d" % i
		cloud.set_meta("fx_kind", "cloud")
		var phase: float = _rand01(i, seed)
		cloud.set_meta("base_angle", TAU * float(i) / 8.0 + phase * 0.5)
		cloud.set_meta("orbit_radius", 17.0 + _rand01(i + 31, seed) * 8.0)
		cloud.set_meta("base_y", 9.5 + _rand01(i + 61, seed) * 3.5)
		cloud.set_meta("phase", phase)
		cloud.set_meta("speed", 0.00028 + _rand01(i + 91, seed) * 0.00018)
		root.add_child(cloud)
		var width: float = 3.6 + _rand01(i + 121, seed) * 2.2
		_detail_mesh(cloud, style_name, shapes[0], Vector3(-width * 0.28, 0.0, 0.0), Vector3(width, 1.15, 1.9), color, "solid", visuals)
		_detail_mesh(cloud, style_name, shapes[1], Vector3(width * 0.24, 0.18, 0.08), Vector3(width * 0.72, 1.05, 1.6), color, "solid", visuals)
		_detail_mesh(cloud, style_name, shapes[2], Vector3(0.0, 0.34, -0.05), Vector3(width * 0.55, 0.92, 1.4), color, "solid", visuals)

func _add_flowers(root: Node3D, style_name: String, biome: String, seed: int, visuals) -> void:
	var palette := [Color(0.96, 0.35, 0.42), Color(0.98, 0.82, 0.24), Color(0.72, 0.42, 0.92), Color(0.96, 0.58, 0.78), Color(0.95, 0.95, 0.88), Color(0.38, 0.70, 0.96)]
	for i in 24:
		var flower := Node3D.new()
		flower.name = "Flower%d" % i
		flower.set_meta("fx_kind", "flower")
		var rx: float = -9.0 + _rand01(i, seed) * 18.0
		var rz: float = 1.55 + _rand01(i + 37, seed) * 2.9
		if _rand01(i + 53, seed) < 0.42:
			rz = -rz
		if biome == "river" and rz < -2.9:
			rz = 1.8 + _rand01(i + 71, seed) * 1.9
		var phase: float = _rand01(i + 97, seed) * TAU
		flower.set_meta("base_position", Vector3(rx, 0.0, rz))
		flower.set_meta("phase", phase)
		root.add_child(flower)
		var height: float = 0.20 + _rand01(i + 131, seed) * 0.14
		var stem_shape := "cylinder" if style_name != "voxel" else "box"
		var blossom_shape := "sphere" if style_name != "voxel" else "box"
		_detail_mesh(flower, style_name, stem_shape, Vector3(0.0, height * 0.5, 0.0), Vector3(0.035, height, 0.035), Color(0.26, 0.56, 0.22), "leaf", visuals)
		var blossom: Color = palette[i % palette.size()]
		_detail_mesh(flower, style_name, blossom_shape, Vector3(0.0, height + 0.035, 0.0), Vector3(0.16, 0.13, 0.16), blossom, "solid", visuals)

func _water_parts(stage: Dictionary) -> Array:
	var result: Array = []
	var parts: Variant = stage.get("parts", [])
	if not parts is Array:
		return result
	for part in parts:
		if part is Dictionary and str(part.get("surface", "")) == "water":
			result.append(part)
	return result

func _add_water_life(root: Node3D, style_name: String, biome: String, seed: int, stage: Dictionary, visuals) -> void:
	var waters: Array = _water_parts(stage)
	if waters.is_empty():
		return
	var water: Dictionary = waters[0]
	var center: Vector3 = water.get("position", Vector3.ZERO)
	var bounds: Vector3 = water.get("size", Vector3(12.0, 0.05, 2.8))
	var top_y: float = center.y + bounds.y * 0.5
	var range_x: float = clampf(bounds.x, 10.0, 24.0)
	var half_x: float = range_x * 0.5
	var ripple_color := Color(0.76, 0.90, 0.98)
	var ripple_shape := "box" if style_name == "voxel" else "sphere"
	for i in 18:
		var ripple := _detail_mesh(root, style_name, ripple_shape, Vector3.ZERO, Vector3(0.9, 0.018, 0.085) if style_name == "voxel" else Vector3(0.9, 0.025, 0.16), ripple_color, "solid", visuals)
		ripple.name = "Ripple%d" % i
		ripple.set_meta("fx_kind", "ripple")
		ripple.set_meta("offset", _rand01(i, seed) * range_x)
		ripple.set_meta("center_x", center.x)
		ripple.set_meta("half_x", half_x)
		ripple.set_meta("range_x", range_x)
		ripple.set_meta("base_z", center.z + (_rand01(i + 29, seed) * 2.0 - 1.0) * bounds.z * 0.34)
		ripple.set_meta("base_y", top_y + 0.018)
		ripple.set_meta("phase", _rand01(i + 59, seed) * TAU)
		ripple.set_meta("speed", 0.055 + _rand01(i + 83, seed) * 0.030)
	if biome == "interior":
		return
	var duck_colors := [Color(0.94, 0.94, 0.90), Color(0.58, 0.38, 0.22), Color(0.88, 0.88, 0.95)]
	var body_shape := "box" if style_name == "voxel" else ("capsule" if style_name == "cartoon" else "sphere")
	for i in 3:
		var duck := Node3D.new()
		duck.name = "Duck%d" % i
		duck.set_meta("fx_kind", "duck")
		duck.set_meta("offset", _rand01(i, seed) * range_x)
		duck.set_meta("center_x", center.x)
		duck.set_meta("half_x", half_x)
		duck.set_meta("range_x", range_x)
		duck.set_meta("base_z", center.z + (_rand01(i + 43, seed) * 2.0 - 1.0) * bounds.z * 0.24)
		duck.set_meta("base_y", top_y + 0.11)
		duck.set_meta("phase", _rand01(i + 67, seed) * TAU)
		root.add_child(duck)
		var body_color: Color = duck_colors[i % duck_colors.size()]
		_detail_mesh(duck, style_name, body_shape, Vector3(0.0, 0.0, 0.0), Vector3(0.38, 0.22, 0.24), body_color, "solid", visuals)
		_detail_mesh(duck, style_name, "sphere" if style_name != "voxel" else "box", Vector3(0.17, 0.15, 0.0), Vector3(0.18, 0.18, 0.17), body_color, "solid", visuals)
		_detail_mesh(duck, style_name, "box", Vector3(0.29, 0.13, 0.0), Vector3(0.10, 0.045, 0.07), Color(0.96, 0.64, 0.18), "solid", visuals)

func _add_birds(root: Node3D, style_name: String, time: String, seed: int, visuals) -> void:
	var color := Color(0.18, 0.20, 0.26)
	if time == "night":
		color = Color(0.34, 0.38, 0.50)
	var body_shape := "box" if style_name == "voxel" else "sphere"
	var wing_shape := "box" if style_name == "voxel" else "sphere"
	for i in 6:
		var bird := Node3D.new()
		bird.name = "Bird%d" % i
		bird.set_meta("fx_kind", "bird")
		var phase: float = _rand01(i, seed)
		bird.set_meta("base_angle", TAU * float(i) / 6.0 + phase * 0.9)
		bird.set_meta("radius", 7.0 + _rand01(i + 23, seed) * 5.0)
		bird.set_meta("base_y", 5.6 + _rand01(i + 47, seed) * 2.2)
		bird.set_meta("phase", phase * TAU)
		bird.set_meta("speed", 0.0018 + _rand01(i + 73, seed) * 0.0010)
		root.add_child(bird)
		_detail_mesh(bird, style_name, body_shape, Vector3.ZERO, Vector3(0.32, 0.16, 0.20), color, "solid", visuals)
		var left_wing := _detail_mesh(bird, style_name, wing_shape, Vector3(-0.24, 0.03, 0.0), Vector3(0.48, 0.045, 0.24), color, "solid", visuals)
		left_wing.set_meta("wing_side", -1.0)
		var right_wing := _detail_mesh(bird, style_name, wing_shape, Vector3(0.24, 0.03, 0.0), Vector3(0.48, 0.045, 0.24), color, "solid", visuals)
		right_wing.set_meta("wing_side", 1.0)

func _add_insects(root: Node3D, style_name: String, biome: String, time: String, seed: int, visuals) -> void:
	if time == "night":
		var firefly_shape := "box" if style_name == "voxel" else "sphere"
		for i in 12:
			var firefly := _detail_mesh(root, style_name, firefly_shape, Vector3.ZERO, Vector3(0.075, 0.075, 0.075), Color(0.98, 0.88, 0.38), "flame", visuals)
			firefly.name = "Firefly%d" % i
			firefly.set_meta("fx_kind", "firefly")
			firefly.set_meta("base_x", -6.5 + _rand01(i, seed) * 13.0)
			firefly.set_meta("base_z", -2.5 + _rand01(i + 31, seed) * 6.5)
			firefly.set_meta("base_y", 0.45 + _rand01(i + 57, seed) * 1.25)
			firefly.set_meta("phase", _rand01(i + 89, seed) * TAU)
		return
	var palette := [Color(0.98, 0.80, 0.24), Color(0.96, 0.48, 0.62), Color(0.55, 0.76, 0.98), Color(0.92, 0.92, 0.96)]
	var wing_shape := "box" if style_name == "voxel" else "sphere"
	for i in 8:
		var butterfly := Node3D.new()
		butterfly.name = "Butterfly%d" % i
		butterfly.set_meta("fx_kind", "butterfly")
		butterfly.set_meta("base_x", -6.0 + _rand01(i, seed) * 12.0)
		butterfly.set_meta("base_z", -2.0 + _rand01(i + 19, seed) * 5.0)
		butterfly.set_meta("base_y", 0.60 + _rand01(i + 43, seed) * 0.75)
		butterfly.set_meta("radius", 0.18 + _rand01(i + 67, seed) * 0.28)
		butterfly.set_meta("phase", _rand01(i + 91, seed) * TAU)
		butterfly.set_meta("speed", 0.045 + _rand01(i + 113, seed) * 0.035)
		root.add_child(butterfly)
		var color: Color = palette[i % palette.size()]
		_detail_mesh(butterfly, style_name, "box", Vector3.ZERO, Vector3(0.05, 0.05, 0.12), Color(0.16, 0.14, 0.12), "solid", visuals)
		var left_wing := _detail_mesh(butterfly, style_name, wing_shape, Vector3(-0.10, 0.01, 0.0), Vector3(0.17, 0.022, 0.20), color, "solid", visuals)
		left_wing.set_meta("wing_side", -1.0)
		var right_wing := _detail_mesh(butterfly, style_name, wing_shape, Vector3(0.10, 0.01, 0.0), Vector3(0.17, 0.022, 0.20), color, "solid", visuals)
		right_wing.set_meta("wing_side", 1.0)

func add_environment(parent: Node3D, style_name: String, stage: Dictionary, seed: int, visuals) -> Node3D:
	var root := Node3D.new()
	root.name = "EnvironmentFX"
	var biome: String = str(stage.get("biome", "forest"))
	var time: String = str(stage.get("time", "day"))
	var weather: String = str(stage.get("weather", "clear"))
	root.set_meta("style_name", style_name)
	root.set_meta("biome", biome)
	root.set_meta("time", time)
	root.set_meta("weather", weather)
	root.set_meta("seed", seed)
	root.set_meta("cloud_count", 0)
	root.set_meta("flower_count", 0)
	root.set_meta("ripple_count", 0)
	root.set_meta("duck_count", 0)
	root.set_meta("bird_count", 0)
	root.set_meta("butterfly_count", 0)
	root.set_meta("firefly_count", 0)
	parent.add_child(root)
	if biome != "interior":
		_add_sky_bodies(root, style_name, time, seed, visuals)
		_add_clouds(root, style_name, time, weather, seed, visuals)
		_add_birds(root, style_name, time, seed, visuals)
		_add_insects(root, style_name, biome, time, seed, visuals)
		if biome in ["forest", "village", "river"]:
			_add_flowers(root, style_name, biome, seed, visuals)
		_add_water_life(root, style_name, biome, seed, stage, visuals)
	else:
		_add_water_life(root, style_name, biome, seed, stage, visuals)
	var counts := {"cloud": 0, "flower": 0, "ripple": 0, "duck": 0, "bird": 0, "butterfly": 0, "firefly": 0}
	for child in root.get_children():
		var kind: String = str(child.get_meta("fx_kind", ""))
		if counts.has(kind):
			counts[kind] += 1
	root.set_meta("cloud_count", counts["cloud"])
	root.set_meta("flower_count", counts["flower"])
	root.set_meta("ripple_count", counts["ripple"])
	root.set_meta("duck_count", counts["duck"])
	root.set_meta("bird_count", counts["bird"])
	root.set_meta("butterfly_count", counts["butterfly"])
	root.set_meta("firefly_count", counts["firefly"])
	update_environment(root, 0)
	return root

func _update_wings(node: Node3D, tick: int, phase: float, amplitude: float, speed: float) -> void:
	var flap: float = sin(float(tick) * speed + phase)
	for child in node.get_children():
		if child.has_meta("wing_side"):
			var side: float = float(child.get_meta("wing_side"))
			child.rotation.z = side * (0.18 + amplitude * absf(flap))

func _flee_offset(position: Vector3, actor_positions: Array, radius: float) -> Vector3:
	var nearest: float = -1.0
	var away := Vector3.ZERO
	for p in actor_positions:
		if p is Vector3:
			var d: float = Vector2(position.x - p.x, position.z - p.z).length()
			if d < radius and (nearest < 0.0 or d < nearest):
				nearest = d
				away = Vector3(position.x - p.x, 0.0, position.z - p.z)
				if away.length() > 0.001:
					away = away.normalized()
				else:
					away = Vector3.RIGHT
	if nearest < 0.0:
		return Vector3.ZERO
	return away * (radius - nearest) * 0.75

func update_environment(root: Node3D, tick: int, camera: Camera3D = null, actor_positions: Array = []) -> void:
	if root == null:
		return
	for child in root.get_children():
		var kind: String = str(child.get_meta("fx_kind", ""))
		if kind in ["firefly", "butterfly"]:
			child.visible = camera == null or camera.global_position.distance_to(child.position) > 1.15
		match kind:
			"cloud":
				var angle: float = float(child.get_meta("base_angle")) + float(tick) * float(child.get_meta("speed"))
				var radius: float = float(child.get_meta("orbit_radius"))
				child.position = Vector3(cos(angle) * radius, float(child.get_meta("base_y")) + 0.18 * sin(float(tick) * 0.01 + float(child.get_meta("phase")) * TAU), sin(angle) * radius)
			"flower":
				child.position = child.get_meta("base_position", Vector3.ZERO)
				child.rotation.z = 0.11 * sin(float(tick) * 0.055 + float(child.get_meta("phase")))
			"ripple":
				var range_x: float = float(child.get_meta("range_x"))
				var offset: float = float(child.get_meta("offset")) + float(tick) * float(child.get_meta("speed"))
				child.position = Vector3(float(child.get_meta("center_x")) - float(child.get_meta("half_x")) + fposmod(offset, range_x), float(child.get_meta("base_y")) + 0.012 * sin(float(tick) * 0.12 + float(child.get_meta("phase"))), float(child.get_meta("base_z")))
			"duck":
				var range_d: float = float(child.get_meta("range_x"))
				var offset_d: float = float(child.get_meta("offset")) + float(tick) * 0.018
				var duck_pos := Vector3(float(child.get_meta("center_x")) - float(child.get_meta("half_x")) + fposmod(offset_d, range_d), float(child.get_meta("base_y")) + 0.016 * sin(float(tick) * 0.09 + float(child.get_meta("phase"))), float(child.get_meta("base_z")))
				duck_pos += _flee_offset(duck_pos, actor_positions, 2.8)
				child.position = duck_pos
				child.rotation.z = 0.05 * sin(float(tick) * 0.07 + float(child.get_meta("phase")))
			"bird":
				var angle_b: float = float(child.get_meta("base_angle")) + float(tick) * float(child.get_meta("speed"))
				var radius_b: float = float(child.get_meta("radius"))
				var bird_pos := Vector3(cos(angle_b) * radius_b, float(child.get_meta("base_y")) + 0.35 * sin(float(tick) * 0.035 + float(child.get_meta("phase"))), sin(angle_b) * radius_b)
				var bird_alert: float = 0.0
				for p in actor_positions:
					if p is Vector3 and Vector2(p.x, p.z).length() < 4.0:
						bird_alert = 1.0
				bird_pos.y += 0.6 * bird_alert
				child.position = bird_pos
				child.rotation.y = -angle_b
				_update_wings(child, tick, float(child.get_meta("phase")), 0.65 + 0.20 * bird_alert, 0.28 + 0.25 * bird_alert)
			"butterfly":
				var angle_t: float = float(tick) * float(child.get_meta("speed")) + float(child.get_meta("phase"))
				var radius_t: float = float(child.get_meta("radius"))
				var butterfly_pos := Vector3(float(child.get_meta("base_x")) + cos(angle_t) * radius_t, float(child.get_meta("base_y")) + 0.12 * sin(float(tick) * 0.17 + float(child.get_meta("phase")) * 2.0), float(child.get_meta("base_z")) + sin(angle_t) * radius_t)
				butterfly_pos += _flee_offset(butterfly_pos, actor_positions, 1.9)
				child.position = butterfly_pos
				child.rotation.y = -angle_t
				_update_wings(child, tick, float(child.get_meta("phase")), 0.85, 0.55)
			"firefly":
				var phase_f: float = float(child.get_meta("phase"))
				var firefly_pos := Vector3(float(child.get_meta("base_x")) + 0.42 * sin(float(tick) * 0.038 + phase_f), float(child.get_meta("base_y")) + 0.22 * sin(float(tick) * 0.066 + phase_f * 1.7), float(child.get_meta("base_z")) + 0.42 * cos(float(tick) * 0.033 + phase_f * 1.3))
				firefly_pos += _flee_offset(firefly_pos, actor_positions, 1.5)
				child.position = firefly_pos
