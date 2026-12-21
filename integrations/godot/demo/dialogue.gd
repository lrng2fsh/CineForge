extends Node
var lines: Array = []
var bubbles: Dictionary = {}
var players: Dictionary = {}
var fps: int = 30
var mouths: Dictionary = {}
var mouth_custom: Dictionary = {}
var heads: Dictionary = {}
func configure(doc: Dictionary, actors: Array, samples: Array) -> bool:
	fps = int(doc.fps)
	var mode: String = str(doc.get("dialogue_mode", "both"))
	if not mode in ["both", "audio", "bubbles", "none"]:
		return false
	var raw = doc.get("dialogue", [])
	if not raw is Array:
		return false
	var appearances: Variant = doc.get("appearances", {})
	if not appearances is Dictionary:
		return false
	var actor_voices: Dictionary = {}
	for j in actors.size():
		var id: String = samples[j].id
		var appearance: Variant = appearances.get(id, {})
		if not appearance is Dictionary:
			return false
		var voice: String = str(appearance.get("voice", "neutral"))
		if not voice in ["neutral", "clear", "deep", "whisper"]:
			return false
		actor_voices[id] = voice
		if actors[j].has_meta("face_mouth") and actors[j].has_meta("face_root"):
			# Reuse the head-pivot face so expression, blink, gaze and speech stay
			# anchored and only scale.y is touched for speech openness.
			var existing_mouth = actors[j].get_meta("face_mouth")
			var existing_face = actors[j].get_meta("face_root")
			heads[id] = existing_face
			mouths[id] = existing_mouth
			mouth_custom[id] = true
			existing_mouth.scale.y = 1.0
		else:
			var face := Node3D.new()
			actors[j].add_child(face)
			if actors[j].has_meta("mouth_anchor"):
				face.position = actors[j].get_meta("mouth_anchor")
			else:
				face.position = Vector3(0,1.62,0.285)
			heads[id] = face
			var mouth := MeshInstance3D.new()
			var shape := BoxMesh.new()
			shape.size = Vector3(0.12,0.06,0.025)
			mouth.mesh = shape
			mouth.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			var mat := StandardMaterial3D.new()
			mat.albedo_color = Color(0.12,0.04,0.04)
			mouth.material_override = mat
			face.add_child(mouth)
			mouth.scale.y = 0.15
			mouths[id] = mouth
			mouth_custom[id] = false
		var label := Label3D.new()
		label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		label.no_depth_test = true
		label.render_priority = 10
		label.font_size = 48
		label.pixel_size = 0.004
		label.outline_size = 12
		label.position = Vector3(0,2.2,0)
		label.visible = false
		label.set_meta("base_position", label.position)
		label.set_meta("base_scale", label.scale)
		actors[j].add_child(label)
		bubbles[id] = label
		var player := AudioStreamPlayer3D.new()
		player.set_meta("voice_style", voice)
		actors[j].add_child(player)
		players[id] = player
	for line in raw:
		if not line is Dictionary:
			return false
		var id: String = str(line.get("actor",""))
		var begin: int = int(line.get("begin",-1))
		var end: int = int(line.get("end",-1))
		if not bubbles.has(id) or begin < 0 or end <= begin or end > int(doc.ticks):
			return false
		var voice: String = str(line.get("voice", actor_voices.get(id, "neutral")))
		if not voice in ["neutral", "clear", "deep", "whisper"]:
			return false
		for previous in lines:
			if previous.actor == id and begin < previous.end and previous.begin < end:
				return false
		var stream: AudioStream = null
		var path: String = str(line.get("audio",""))
		if mode in ["both","audio"] and not path.is_empty():
			if not path.begins_with("res://audio/") or ".." in path:
				return false
			stream = load(path) as AudioStream
			if stream == null:
				return false
		var raw_visemes: Variant = line.get("visemes", [])
		if not raw_visemes is Array or raw_visemes.size() > int(doc.ticks):
			return false
		for viseme in raw_visemes:
			if not (viseme is int or viseme is float) or float(viseme) != float(int(viseme)) or int(viseme) < 0 or int(viseme) > 4:
				return false
		lines.append({"actor":id,"begin":begin,"end":end,"text":str(line.get("text","")),"voice":voice,"bubble":mode in ["both","bubbles"] and bool(line.get("bubble",true)),"stream":stream,"mouth":mode != "none","expression":str(line.get("expression","neutral")),"amplitudes":line.get("amplitudes",[]),"visemes":raw_visemes})
	return true
func _bubble_bounds(label: Label3D, camera: Camera3D) -> Dictionary:
	var pos: Vector3 = label.global_position
	var depth: float = -camera.to_local(pos).z
	if depth <= 0.05:
		return {"behind": true}
	var right: Vector3 = camera.global_transform.basis.x.normalized()
	var up: Vector3 = camera.global_transform.basis.y.normalized()
	var world_h: float = label.font_size * label.pixel_size * 1.15
	var world_w: float = world_h * 0.55 * maxf(1.0, float(label.text.length())) + world_h * 0.35
	var box: AABB = label.get_aabb()
	if box.size.x > 0.001 and box.size.y > 0.001:
		world_w = box.size.x * 1.06
		world_h = box.size.y * 1.15
	var half_w: float = world_w * 0.5 * absf(label.scale.x)
	var half_h: float = world_h * 0.5 * absf(label.scale.y)
	var left: Vector2 = camera.unproject_position(pos - right * half_w)
	var right_px: Vector2 = camera.unproject_position(pos + right * half_w)
	var top: Vector2 = camera.unproject_position(pos + up * half_h)
	var bottom: Vector2 = camera.unproject_position(pos - up * half_h)
	return {
		"behind": false,
		"depth": depth,
		"center": camera.unproject_position(pos),
		"min_x": minf(left.x, right_px.x),
		"max_x": maxf(left.x, right_px.x),
		"min_y": minf(top.y, bottom.y),
		"max_y": maxf(top.y, bottom.y)
	}

## Keep visible dialogue bubbles inside the camera viewport. Called after the
## camera is positioned for the current frame; resets each bubble first so the
## clamp is stateless and deterministic.
func clamp_bubbles(camera: Camera3D, viewport_size: Vector2) -> void:
	if camera == null or viewport_size.x <= 1.0 or viewport_size.y <= 1.0:
		return
	var margin: float = 16.0
	for id in bubbles:
		var label: Label3D = bubbles[id]
		label.position = label.get_meta("base_position", Vector3(0, 2.2, 0))
		label.scale = label.get_meta("base_scale", Vector3.ONE)
		if not label.visible or label.text.is_empty():
			continue
		var bounds: Dictionary = _bubble_bounds(label, camera)
		if bool(bounds.get("behind", true)):
			continue
		var available_w: float = maxf(32.0, viewport_size.x - margin * 2.0)
		var width_px: float = float(bounds.max_x) - float(bounds.min_x)
		if width_px > available_w:
			var factor: float = clampf(available_w / width_px, 0.3, 1.0)
			label.scale = label.get_meta("base_scale", Vector3.ONE) * factor
			bounds = _bubble_bounds(label, camera)
			if bool(bounds.get("behind", true)):
				continue
		var shift_x: float = 0.0
		var shift_y: float = 0.0
		if float(bounds.min_x) < margin:
			shift_x = margin - float(bounds.min_x)
		elif float(bounds.max_x) > viewport_size.x - margin:
			shift_x = (viewport_size.x - margin) - float(bounds.max_x)
		if float(bounds.min_y) < margin:
			shift_y = margin - float(bounds.min_y)
		elif float(bounds.max_y) > viewport_size.y - margin:
			shift_y = (viewport_size.y - margin) - float(bounds.max_y)
		if absf(shift_x) > 0.01 or absf(shift_y) > 0.01:
			var target_screen: Vector2 = (bounds.center as Vector2) + Vector2(shift_x, shift_y)
			label.global_position = camera.project_position(target_screen, float(bounds.depth))

func advance(tick: int):
	for id in mouths:
		mouths[id].scale.y = 1.0 if mouth_custom.get(id, false) else 0.15
		mouths[id].scale.x = float(mouths[id].get_meta("expression_scale_x", 1.0))
		heads[id].rotation.z = 0.0
	for label in bubbles.values():
		label.visible = false
	for line in lines:
		if tick == line.end:
			players[line.actor].stop()
	for line in lines:
		if tick >= line.begin and tick < line.end:
			var label: Label3D = bubbles[line.actor]
			label.text = line.text
			label.visible = line.bubble
			if line.mouth:
				var elapsed: int = tick - int(line.begin)
				var openness: float = 0.2 + 0.8 * abs(sin(float(elapsed) / fps * 19.0))
				if line.amplitudes is Array and elapsed < line.amplitudes.size():
					openness = clampf(float(line.amplitudes[elapsed]),0.0,1.0)
				var shape_width: float = 1.0
				if line.visemes is Array and elapsed < line.visemes.size():
					var viseme: int = int(line.visemes[elapsed])
					var viseme_open: float = 0.10
					match viseme:
						1:
							shape_width = 0.86
							viseme_open = 0.45
						2:
							shape_width = 0.96
							viseme_open = 0.70
						3:
							shape_width = 1.10
							viseme_open = 1.0
						4:
							shape_width = 0.82
							viseme_open = 0.80
					openness = clampf(openness * viseme_open, 0.0, 1.0)
				if mouth_custom.get(line.actor, false):
					mouths[line.actor].scale.y = 1.0 + 1.8 * openness
				else:
					mouths[line.actor].scale.y = maxf(0.15, openness)
				mouths[line.actor].scale.x = float(mouths[line.actor].get_meta("expression_scale_x", 1.0)) * shape_width
				var tilt: float = 0.06 if line.expression == "happy" else 0.025
				heads[line.actor].rotation.z = tilt * sin(float(elapsed)/fps*5.0)
			if tick == line.begin and line.stream != null:
				var player: AudioStreamPlayer3D = players[line.actor]
				player.set_meta("voice_style", line.voice)
				player.stream = line.stream
				player.play()
