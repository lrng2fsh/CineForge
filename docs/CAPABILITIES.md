# Capability registry prototype
Native named handlers expand typed actions into MovieIR. Unknown names and duplicate registrations are rejected. Built-in move is the first capability; custom native handlers can be registered without changing dispatch. This is an in-process registry, not dynamic binary loading or arbitrary code execution from JSON. Gesture, dialogue and object manipulation require richer IR and rendering support. CI and visual verification pending.

Pose capabilities: face (destination.x is yaw radians, held after start), wave (procedural arm pitch envelope, destination ignored). These can overlap movement; same-channel overlaps are rejected. The Godot playback loop now consumes per-actor samples instead of stale encounter fields. Object interaction remains pending; arm identity and visual motion need verification.


## Animation V3 semantic pose contract
Pose samples now carry a canonical named channel dictionary (root offsets/yaw, gait, torso, arm/leg joint pitch/roll, head look, gaze, blink, bounded expression weights) in addition to the original legacy fields. Channels are absolute values per tick (radians or metres, neutral zero), so renderer joints reset every frame and never accumulate. Native `ChannelClip` keyframes provide deterministic linear/easing interpolation with blend weight and automatic neutral reset outside the clip window; `PoseCompositor` layers locomotion, facing, speech, gesture, combat, airborne and defeat with explicit priority (Defeat > Airborne > Combat > Gesture > Speech > Facing > Locomotion) and rejects conflicting same-kind channel ownership. Godot maps channels to existing voxel pivots; no IK or physics is implied.

