extends Node
var lines: Array = []
var bubbles: Dictionary = {}
var players: Dictionary = {}
var fps: int = 30
func configure(doc: Dictionary, actors: Array, samples: Array) -> bool:
	fps = int(doc.fps)
	var mode: String = str(doc.get("dialogue_mode", "both"))
	if not mode in ["both", "audio", "bubbles", "none"]:
		return false
	var raw = doc.get("dialogue", [])
	if not raw is Array:
		return false
	for j in actors.size():
		var id: String = samples[j].id
		var label := Label3D.new()
		label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		label.font_size = 48
		label.pixel_size = 0.004
		label.outline_size = 12
		label.position = Vector3(0,2.2,0)
		label.visible = false
		actors[j].add_child(label)
		bubbles[id] = label
		var player := AudioStreamPlayer3D.new()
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
		lines.append({"actor":id,"begin":begin,"end":end,"text":str(line.get("text","")),"bubble":mode in ["both","bubbles"] and bool(line.get("bubble",true)),"stream":stream})
	return true
func advance(tick: int):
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
			if tick == line.begin and line.stream != null:
				var player: AudioStreamPlayer3D = players[line.actor]
				player.stream = line.stream
				player.play()
