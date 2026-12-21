# Voxel visual baseline

The Godot adapter now uses a reusable visual style module. Original deterministic 16x16 procedural textures (grass, foliage, wood, stone, clothing and skin) are cached by surface type; materials are shared by color and surface. No downloaded art or generative models are required.

A procedural blue sky, ambient sky-colored fill, warm shadow-casting sun and unshadowed cool fill replace the original flat gray background and single light. Shadow blur is requested; the Compatibility renderer may limit the effect. The expanded visual ground plane does not change the navigation bounds. Tree and prop footprints remain unchanged.

Each arm pivot owns a skin-colored hand block and a named hand socket registered in the actor's `rig_map` (`left_hand`, `right_hand`). The procedural sword is parented to `right_hand`, its grip transform is re-applied absolutely, and a stale parent is repaired from the mapping instead of leaving a prop floating. Combat pose channels drive arm, torso, leg and bounded root offsets; the sword follows the hand as the arm rotates and is hidden (not left detached) when unequipped.

Eyes/pupils, brows and a three-segment mouth are placed on the native head's +Z face under a neck pivot shared with the head and hair blocks, so head yaw/pitch/roll keeps every feature anchored and the dialogue mouth anchor is computed from head geometry. Pose channels drive head rotation, pupil gaze offsets, deterministic blinking, brow shapes and mouth width/corner lifts; dialogue remains independent by changing only mouth `scale.y` openness and the existing face tilt. Legacy actors without a face rig still receive the fallback dialogue mouth. Existing character recipes, rigs, dialogue modes, object interactions and native timelines remain compatible.

The renderer still uses Godot Compatibility and 1280x720 at 30 fps. No high-end post-processing or external assets are needed. The visual smoke test checks deterministic textures, material reuse, anchored face placement, head/face channel mapping and clamping, expression/blink/gaze reset, independent speech openness, optional speech modes and environment configuration headlessly; local GPU movies were inspected for Slice C. Cinematic occlusion, IK, viseme lip-sync, additional expressions and more sophisticated terrain remain future milestones.

For an existing successful Windows build, pull this update and run the render-only script; no C++ source has changed. Rebuild if the DLL is missing or older than the previous Windows build milestone.
