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

## Bounded facial channels -> anchored voxel face features. Every call writes
## absolute transforms from the stored neutral bases; speech openness (mouth
## scale.y) is intentionally not touched here so dialogue stays independent.
func apply_face_channels(actor: Node3D, pose: Dictionary) -> void:
	if not actor.has_meta("face_rig"):
		return
	var rig: Dictionary = actor.get_meta("face_rig")
	var size: Vector3 = rig["size"]
	var happy: float = clampf(float(pose.get("happy", 0.0)), 0.0, 1.0)
	var worried: float = clampf(float(pose.get("worried", 0.0)), 0.0, 1.0)
	var angry: float = clampf(float(pose.get("angry", 0.0)), 0.0, 1.0)
	var surprised: float = clampf(float(pose.get("surprised", 0.0)), 0.0, 1.0)
	var sad: float = clampf(float(pose.get("sad", 0.0)), 0.0, 1.0)
	var blink: float = clampf(float(pose.get("blink", 0.0)), 0.0, 1.0)
	var gaze_x: float = clampf(float(pose.get("gaze_x", 0.0)), -1.0, 1.0)
	var gaze_y: float = clampf(float(pose.get("gaze_y", 0.0)), -1.0, 1.0)
	var eye_scale_y: float = maxf(0.06, 1.0 - 0.94 * blink) * (1.0 + 0.16 * surprised - 0.08 * happy - 0.05 * angry)
	var eye_scale_x: float = 1.0 + 0.12 * surprised - 0.02 * happy
	var whites: Array = rig["eye_whites"]
	var pupils: Array = rig["pupils"]
	for i in whites.size():
		var eye: MeshInstance3D = whites[i]
		var eye_base: Vector3 = eye.get_meta("base_scale")
		eye.position = eye.get_meta("base_pos")
		eye.scale = Vector3(eye_base.x * eye_scale_x, eye_base.y * eye_scale_y, eye_base.z)
		var pupil: MeshInstance3D = pupils[i]
		var pupil_base_pos: Vector3 = pupil.get_meta("base_pos")
		var pupil_base: Vector3 = pupil.get_meta("base_scale")
		pupil.position = pupil_base_pos + Vector3(
			gaze_x * size.x * 0.20 * 0.26,
			-gaze_y * size.y * 0.18 * 0.22, 0.0)
		pupil.scale = Vector3(pupil_base.x, pupil_base.y * eye_scale_y, pupil_base.z)
		pupil.visible = blink < 0.90
	var brow_lift: float = (0.08 * surprised + 0.03 * happy - 0.02 * angry - 0.03 * sad) * size.y
	var brows: Array = rig["brows"]
	for brow_node in brows:
		var brow: MeshInstance3D = brow_node
		var base_pos: Vector3 = brow.get_meta("base_pos")
		var side: float = -1.0 if base_pos.x < 0.0 else 1.0
		var brow_roll: float = (-side * 0.28 * worried) + (side * 0.30 * angry) + (-side * 0.22 * sad) + (-side * 0.05 * happy)
		brow.position = base_pos + Vector3(0.0, brow_lift, 0.0)
		brow.rotation = Vector3(0.0, 0.0, brow_roll)
	var mouth: Node3D = rig["mouth"]
	mouth.scale.x = clampf(1.0 + 0.22 * happy - 0.12 * worried - 0.20 * sad - 0.10 * angry + 0.04 * surprised, 0.55, 1.4)
	var corner_lift: float = (0.075 * happy - 0.025 * worried - 0.055 * sad - 0.015 * angry + 0.01 * surprised) * size.y
	var corners: Array = rig["mouth_corners"]
	for corner_node in corners:
		var corner: MeshInstance3D = corner_node
		var base_pos: Vector3 = corner.get_meta("base_pos")
		corner.position = Vector3(base_pos.x, base_pos.y + corner_lift, base_pos.z)
		corner.rotation = Vector3.ZERO

## Canonical semantic pose channels -> original voxel pivots. Every frame sets
## all mapped joints from absolute values, so nothing accumulates across renders.
func apply_pose_channels(actor: Node3D, limbs: Array, sword: Node3D, sample: Dictionary, pose: Dictionary) -> void:
	var yaw: float = float(pose.get("yaw", sample.get("yaw", 0.0)))
	var offset := Vector3(float(pose.get("root_x", 0.0)), float(pose.get("root_y", 0.0)), float(pose.get("root_z", 0.0)))
	actor.position = Vector3(sample.position) + Basis(Vector3.UP, yaw) * offset
	actor.rotation = Vector3(float(pose.get("torso_pitch", 0.0)), yaw + float(pose.get("torso_yaw", 0.0)), float(pose.get("torso_roll", 0.0)))
	if actor.has_meta("head_pivot"):
		var head_pivot: Node3D = actor.get_meta("head_pivot")
		head_pivot.rotation = Vector3(
			clampf(float(pose.get("head_pitch", 0.0)), -0.6, 0.6),
			clampf(float(pose.get("head_yaw", 0.0)), -1.1, 1.1),
			clampf(float(pose.get("head_roll", 0.0)), -0.5, 0.5))
	apply_face_channels(actor, pose)
	if limbs.size() >= 4:
		limbs[0].rotation = Vector3(float(pose.get("left_arm_pitch", 0.0)), 0.0, float(pose.get("left_arm_roll", 0.0)))
		limbs[1].rotation = Vector3(float(pose.get("right_arm_pitch", 0.0)), 0.0, float(pose.get("right_arm_roll", 0.0)))
		limbs[2].rotation = Vector3(float(pose.get("left_leg_pitch", 0.0)), 0.0, float(pose.get("left_leg_roll", 0.0)))
		limbs[3].rotation = Vector3(float(pose.get("right_leg_pitch", 0.0)), 0.0, float(pose.get("right_leg_roll", 0.0)))
	if sword != null:
		var attachment: String = str(sample.get("attachment", "sword" if bool(sample.get("sword", false)) else "none"))
		sword.visible = attachment == "sword"

func apply(actor: Node3D, limbs: Array, sword: Node3D, sample: Dictionary) -> void:
	if sample.has("pose") and sample["pose"] is Dictionary:
		apply_pose_channels(actor, limbs, sword, sample, sample["pose"])
		return
	var gait: float = float(sample.get("gait", 0.0))
	var zombie: bool = bool(sample.get("zombie", false))
	var swing: float = float(sample.get("swing", 0.0))
	var guard: float = float(sample.get("guard", 0.0))
	var dodge: float = float(sample.get("dodge", 0.0))
	var reaction: float = float(sample.get("reaction", 0.0))
	var draw: float = float(sample.get("draw", 0.0))
	actor.position = sample.position
	actor.rotation = Vector3(0, float(sample.yaw), 0)
	if actor.has_meta("head_pivot"):
		var head_pivot: Node3D = actor.get_meta("head_pivot")
		head_pivot.rotation = Vector3.ZERO
	apply_face_channels(actor, {})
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
