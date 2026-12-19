extends Node3D
var actor := Node3D.new()
var limbs: Array[Node3D] = []
var frames: Array
var index := 0
func box(parent: Node3D, size: Vector3, center: Vector3, color: Color) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = size
	m.mesh = mesh
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	m.material_override = mat
	parent.add_child(m)
	m.position = center
	return m
func _ready():
	var bridge = ClassDB.instantiate("CineForgeBridge")
	if bridge == null:
		get_tree().quit(1)
		return
	add_child(actor)
	var blocks: Array = bridge.humanoid(1.8)
	frames = bridge.walk(Vector3.ZERO, Vector3(3,0,0), 2.0, 30)
	if blocks.size() != 6 or frames.size() != 61:
		get_tree().quit(2)
		return
	for i in blocks.size():
		var b: Dictionary = blocks[i]
		var color := Color.FOREST_GREEN if i == 0 or i == 2 or i == 3 else Color.STEEL_BLUE
		if i >= 2:
			var pivot := Node3D.new()
			actor.add_child(pivot)
			pivot.position = b.center + Vector3(0,b.size.y/2,0)
			box(pivot,b.size,Vector3(0,-b.size.y/2,0),color)
			limbs.append(pivot)
		else:
			box(actor,b.size,b.center,color)
	box(self,Vector3(14,0.2,10),Vector3(1,-0.1,0),Color.DARK_OLIVE_GREEN)
	var camera := Camera3D.new()
	add_child(camera)
	camera.position = Vector3(5,3,7)
	camera.look_at(Vector3(1.5,0.9,0))
	camera.current = true
	var light := DirectionalLight3D.new()
	add_child(light)
	light.rotation_degrees = Vector3(-45,-30,0)
	light.shadow_enabled = true
func _process(_delta):
	if frames.is_empty():
		return
	var f: Dictionary = frames[index]
	actor.position = f.position
	for i in limbs.size():
		limbs[i].rotation.x = f.angle * (1 if i % 2 == 0 else -1)
	index += 1
	if index >= frames.size():
		get_tree().quit()
