# Architecture (current at P9 complete; future refinements)

CineForge is a C++20 procedural animation and cinematic rendering engine, not a video diffusion model. The current pipeline runs end to end from a constrained English script to a versioned scene plan, then through Godot and FFmpeg.

```text
User intent / constrained English
    -> optional external prompt translator (explicit opt-in)
    -> native text director and capability registry
    -> story JSON (ordered MovieIR scene documents)
    -> validation + continuity + spatial constraints
    -> deterministic world / character / object factories
    -> fixed-tick motion + action/interaction sampling
    -> automatic shot planning + camera scoring
    -> Godot GDExtension
    -> semantic rig + style provider (voxel / lowpoly / cartoon), procedural environment/lighting, dialogue/audio
    -> fixed-FPS AVI clips
    -> FFmpeg MP4 clips and final concatenated movie
```

## Components and ownership
| Component | Current files | Responsibility |
|---|---|---|
| Native core / canonical motion | engine/core.*, animation.hpp, movie_ir.hpp, choreography.hpp | Renderer-neutral geometry, semantic pose channels/clips/layers and deterministic sampling |
| Capability and text planning | engine/capabilities.hpp, text_director.*, director.hpp | Action expansion (including cast enter/exit presence), restricted English grammar with persistent objects, dialogue-based shots |
| Asset and world generation | engine/assets.hpp, engine/asset_import.hpp, engine/sha256.hpp, world.hpp, stage.hpp, layout.hpp | Procedural character recipes/registry/accessories and role contracts; authorized bounded PNG/OBJ imports with provenance and SHA-256 verification; seeded stage recipes and obstacles |
| Spatial / object / camera | engine/navigation.hpp, objects.hpp, shots.hpp, composition.hpp | Route validation, interactions, shot evaluation |
| Multi-scene state | engine/story.hpp, engine/story_document.hpp, engine/json.hpp, text_director.cpp, scripts/render-story.ps1 | Native story resolver is the validated continuity source for story JSON; planner emits matching per-location state and object events; render script invokes the resolver instead of duplicating rules |
| Native CLI | applications/main.cpp, engine/studio.hpp, CMakeLists.txt | No-arg motion demo, `plan`, capability/validation/resolution and `story-info`/`story-edit` creator commands; not itself a movie encoder |
| Godot native bridge | integrations/godot/extension.cpp, CMakeLists.txt | Typed data conversion, scene compilation, geometry and timeline export via GDExtension |
| Renderer | integrations/godot/demo/main.gd, combat_rig.gd, dialogue.gd, visual_style.gd, style_voxel.gd, style_lowpoly.gd, style_cartoon.gd, environment_fx.gd | Procedural mesh/materials, style providers sharing the semantic rig contract, ambient clouds/flowers/water-life/wildlife details, actor pose playback, world, camera, lighting, audio/bubbles |
| Tooling | scripts/build-windows.ps1, render-windows.ps1, render-story.ps1, generate-windows.ps1, studio.ps1, benchmark-challenges.ps1, package-release.ps1, synthesize-dialogue.py | Incremental builds, single/multi-clip rendering, CLI creator workflow (libraries/preview/edit/preview-final render), 20-story challenge benchmark, release packaging, optional LLM translation and speech preprocessing with character-style/provider voice resolution |

The adapter pins godot-cpp 4.3 stable; MSVC build configuration is isolated to avoid CRT/iterator-debug mismatch. The current Compatibility renderer and 720p/30 fps baseline target a modest GPU. Do not change the pin or renderer without a documented, validated compatibility/performance reason.

## Ownership boundaries
- Planning describes **what happens**, not GPU commands or arbitrary executable code. Validate untrusted plans; an unsupported request must fail with actionable feedback.
- Native simulation owns semantic actions, time/positions, scene identity, attachment/continuity, presence/visibility and motion intent. Rendering consumes samples; do not encode narrative rules in GDScript or renderer-specific JSON.
- Data-driven styles share a semantic/rig contract (`docs/STYLE_PROVIDERS.md`): `main.gd` selects `style_voxel.gd`, `style_lowpoly.gd` or `style_cartoon.gd`, which consume the same native character blocks, limb pivots, hand sockets, head/face rig metadata and authorized imports while leaving camera/animation compilation untouched. Keep style differences in renderer providers, not the core or scene grammar.
- Story continuity is owned by native code (`story_document.hpp`/`story.hpp`). `scripts/render-story.ps1` only invokes `cineforge resolve-story`; do not reintroduce PowerShell continuity rules. The text planner still builds its scenes incrementally for grammar scheduling and is tested to agree with the resolver on revisited/dropped state.
- The optional translator is a Chat Completions-compatible endpoint returning restricted English clauses; no mandatory LLM. It is not a fully validated long-form story generator. Speech tools are separate and opt-in.
- Character imports are local-only and limited to verified PNG textures and restricted static OBJ geometry. The declared license/provenance is required metadata, not an automatic legal determination. Actual external speech-provider execution and end-to-end audio mux remain outside the P2 verification.

See [HANDOFF.md](HANDOFF.md) for verification status and known gaps; [ROADMAP.md](ROADMAP.md) for the future architecture.

