# Voxel visual baseline

The Godot adapter now uses a reusable visual style module. Original deterministic 16x16 procedural textures (grass, foliage, wood, stone, clothing and skin) are cached by surface type; materials are shared by color and surface. No downloaded art or generative models are required.

A procedural blue sky, ambient sky-colored fill, warm shadow-casting sun and unshadowed cool fill replace the original flat gray background and single light. Shadow blur is requested; the Compatibility renderer may limit the effect. The expanded visual ground plane does not change the navigation bounds. Tree and prop footprints remain unchanged.

Eyes and pupils are placed on the native head's +Z face; the dialogue mouth anchor is computed from the head geometry, rather than being embedded inside the head. Existing character recipes, rigs, dialogue modes, object interactions and native timelines remain compatible.

The renderer still uses Godot Compatibility and 1280x720 at 30 fps. No high-end post-processing or external assets are needed. The visual smoke test checks deterministic textures, material reuse, face placement, dialogue and environment configuration headlessly; real movie appearance and performance must be evaluated on a GPU. Cinematic occlusion, full facial rigs, character animation improvements and more sophisticated terrain remain future milestones.

For an existing successful Windows build, pull this update and run the render-only script; no C++ source has changed. Rebuild if the DLL is missing or older than the previous Windows build milestone.
