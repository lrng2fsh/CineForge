extends RefCounted
# Primitive original voxel sword: grip, crossguard, blade and inset highlight.
func make_sword(visuals, arm: Node3D, length: float) -> Node3D:
	var sword := Node3D.new()
	sword.name = "VoxelSword"
	arm.add_child(sword)
	sword.position = Vector3(0, -length + 0.12, 0.10)
	visuals.box(sword, Vector3(0.09,0.19,0.09), Vector3(0,0,0), Color(0.24,0.15,0.09), "wood")
	visuals.box(sword, Vector3(0.26,0.07,0.11), Vector3(0,-0.11,0), Color(0.78,0.56,0.20), "solid")
	visuals.box(sword, Vector3(0.14,0.55,0.07), Vector3(0,-0.42,0), Color(0.70,0.78,0.84), "solid")
	visuals.box(sword, Vector3(0.08,0.10,0.07), Vector3(0,-0.74,0), Color(0.83,0.88,0.93), "solid")
	sword.visible = false
	return sword

func apply(actor: Node3D, limbs: Array, sword: Node3D, sample: Dictionary) -> void:
	var gait: float = float(sample.get("gait", 0.0))
	var zombie: bool = bool(sample.get("zombie", false))
	var swing: float = float(sample.get("swing", 0.0))
	var guard: float = float(sample.get("guard", 0.0))
	var dodge: float = float(sample.get("dodge", 0.0))
	var reaction: float = float(sample.get("reaction", 0.0))
	var draw: float = float(sample.get("draw", 0.0))
	actor.position = sample.position
	actor.rotation = Vector3(0, float(sample.yaw), 0)
	for i in limbs.size():
		limbs[i].rotation = Vector3(gait * (1 if i % 2 == 0 else -1), 0, 0)
	if limbs.size() < 4:
		return
	if zombie:
		limbs[0].rotation.x = -1.35 + gait * 0.22
		limbs[1].rotation.x = -1.35 - gait * 0.16
		limbs[2].rotation.x *= 0.55
		limbs[3].rotation.x *= 0.55
		actor.rotation.z = gait * 0.12
	limbs[0].rotation.x -= float(sample.get("wave", 0.0))
	if sword != null:
		sword.visible = bool(sample.get("sword", false))
		if sword.visible:
			limbs[1].rotation.x -= 0.25
	if absf(swing) > 0.001:
		limbs[1].rotation.x = -1.8 * maxf(swing, 0.0) - 1.15 * maxf(-swing, 0.0)
		limbs[1].rotation.z = -0.45 * absf(swing)
		actor.rotation.x = -0.15 * swing
	if draw > 0.0:
		limbs[1].rotation.x -= 1.0 * draw
		limbs[1].rotation.z += 0.35 * draw
	if guard > 0.0:
		limbs[0].rotation.x = -1.45 * guard
		limbs[1].rotation.x = -1.45 * guard
		limbs[0].rotation.z = 0.35 * guard
		limbs[1].rotation.z = -0.35 * guard
	if dodge > 0.0:
		actor.rotation.z += 0.42 * dodge
		actor.position += actor.transform.basis.x.normalized() * (0.22 * dodge)
		limbs[2].rotation.x -= 0.25 * dodge
		limbs[3].rotation.x += 0.25 * dodge
	if reaction > 0.0:
		actor.rotation.x -= 0.45 * reaction
		limbs[0].rotation.x -= 0.55 * reaction
		limbs[1].rotation.x -= 0.55 * reaction
