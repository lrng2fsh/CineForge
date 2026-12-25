# Style providers (P8)

CineForge keeps one native timeline/camera compiler and swaps renderer-side visual providers. The default remains the original procedural voxel look.

## Selection and validation

- Scene/story JSON accepts `"visual_style": "voxel" | "lowpoly" | "cartoon" | "anime"` (omitted = `voxel`). `studio.ps1 -Command new` defaults to original blocky `voxel` when `-Style` is omitted.
- `engine/stage.hpp` owns the supported list; `story_document.hpp` validates it in `cineforge resolve-story`, and `planner_capabilities`/`bridge.capability_manifest()` advertises `visual_styles`.
- `scripts/render-story.ps1 -VisualStyle voxel|lowpoly|cartoon|anime` overrides every scene after resolution, records `visual_style_override` in the job manifest, and bakes the style into the resolved story/cache key. Per-scene styles in story JSON are preserved without an override.
- `examples/style-showcase.json` renders the same forest/glade cast across `voxel`, `lowpoly` and `cartoon` scenes.

## Shared semantic rig and animation contract

Each provider lives in `integrations/godot/demo/style_*.gd` (loaded by `main.gd`) and implements:

- `build_actor_visuals(actor, blocks, frames_list, actor_index, imports, visuals, combat_rig) -> Dictionary` returning `limbs` (order: left arm, right arm, left leg, right leg), `sword`, `head_pivot`, `skin_color`, `accessories`.
- `add_prop(parent, prop, visuals)` for stage trees/rocks.

Providers consume the same native character blocks (head/torso/arms/legs/hair plus ordered accessories), attach accessories to the head pivot or actor/torso root, register `left_hand`/`right_hand`/limb rig nodes, parent the sword to the right hand socket, create the shared face rig, and return the same metadata consumed by `combat_rig.gd` and `dialogue.gd`. Role contracts, semantic pose channels, gait/wave/combat animation, dialogue bubbles/audio, weather/FX, lighting and camera are unchanged. Authorized bounded PNG/OBJ imports keep the same provenance/hash checks and attach to the same pivots in every style.

## Visual differences

| Provider | Characters | Props/world dressing |
|---|---|---|
| `voxel` (original default) | Box blocks with added dark belt/shoes and lighter collar/cuffs, nearest-filter procedural textures | Box trees/rocks/clamshell castles and dragons |
| `lowpoly` | Faceted low-segment spheres/cylinders | Faceted cone/cylinder trees, low-segment sphere rocks |
| `cartoon` | Smooth higher-segment spheres and capsule limbs/torso | Rounded sphere/capsule trees and rocks |
| `anime` | Cel-banded shader (`anime_toon.gdshader`), dark inverted-hull outlines, larger anime eyes/brows, hair bangs + ahoge spike, rounded capsule body | Rounded outlined trees/rocks and cel-shaded stage boxes/objects via `make_box` |

All providers use the shared procedural material palette/maps and original procedural geometry; no third-party art assets are introduced. `examples/anime-showcase.json` (created through `studio.ps1 new`, default anime style + adventure music/SFX) exercises the style and was preview-rendered/reviewed (240 frames, 640x360, decode OK, 543,375 bytes, 19.41 s).

## Equivalence and verification

`integrations/godot/demo/character_smoke.gd` builds the same full recipe (including authorized texture/mesh imports, accessories and sword) with every provider, checks shared rig sockets/attachments/role-contract pose behavior and provider mesh types, and compiles one scene (move/wave, objects, shots, fades) with `visual_style` set to each value. The compiled camera/target/actor/object/fade samples must serialize identically across all three styles. `visual_smoke.gd` checks provider prop meshes. Native `story_document_tests`/`planner_tests` cover style validation/preservation and capability discovery.

## Current limits

- Terrain/stage blocks, held objects, hand/sword primitives and facial feature boxes currently reuse shared primitive geometry; providers differentiate character/prop geometry rather than replacing the whole renderer or world generator.
- No skinned/rigged glTF/FBX/GLB import, IK, automatic 2D-to-3D conversion, style-specific lighting/post-processing, LODs or photoreal shading. Cartoon/low-poly remain original procedural prototype styles, not production art pipelines.
- Visual_style is selected via JSON or the render-script override; the constrained English planner does not yet parse a style clause.
