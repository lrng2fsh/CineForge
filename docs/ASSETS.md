# Procedural asset factory

Native recipes produce semantic voxel parts with bounded dimensions and material colors. All geometry is original and procedural; recipes are deterministic for the same validated input, and unknown kinds or invalid parameters are rejected.

## Characters

`engine/assets.hpp` turns a `CharacterRecipe` into semantic parts consumed by the Godot adapter:
- Legacy fields: `skin`, `shirt`, `pants`, `hair` (RGB in 0..1) and `build` (0.7-1.3); base height is `height` (0.5-3.0, default 1.8).
- Optional metadata: `role` (lowercase identifier, default `hero`), `voice` (`neutral`, `clear`, `deep`, `whisper`) and `accessories` (ordered, deduplicated subset of `hat`, `scarf`, `backpack`, `shoulder_pads`).
- Output: the original seven blocks in their original order (`head`, `torso`, `left_arm`, `right_arm`, `left_leg`, `right_leg`, `hair`) plus at most six deterministic accessory blocks (13 total), each with an `attach` pivot (`head` or `torso`).
- `CharacterRegistry` stores validated recipes by stable actor ID and rejects malformed/duplicate IDs. Role contracts and joint/attachment validation live alongside the recipe model; see [CHARACTER_FACTORY_V3.md](CHARACTER_FACTORY_V3.md).
- `asset_ref`/`asset_sha256` legacy flat fields are rejected; use typed `texture`/`mesh` imports with bounded local provenance and SHA-256 verification (see [CHARACTER_FACTORY_V3.md](CHARACTER_FACTORY_V3.md)).

Godot builds animated rigs from the optional scene `appearances` dictionary keyed by actor ID. Head accessories (hat, hair, face) share the neck/head pivot; scarf, backpack and shoulder pads attach to the torso root, so height variation and head/torso motion stay aligned. Existing appearance JSON with only color/build keys remains valid. Unknown fields, unsupported accessories, malformed values and unsupported asset references fail explicitly instead of being ignored.

## Props and buildings

Furniture and building recipes support `table`, `chair`, a simple open-front `house` shell, procedural `fence`/`well`/`lamp` village dressing, and procedural block-built `castle` and `dragon` set pieces; `layout_set` places bounded requests with a seed and extent, and scene `set_assets` places explicit positioned/scaled/yawed pieces and registers navigation footprints. `castle` composes corner towers, stepped roofs, walls, gate, keep, battlements and windows; `dragon` composes a block dragon with body, neck/head/jaw, horns, wings, tail, legs and spine spikes from a single palette. Inputs are bounded and unknown kinds are rejected. `dragon` set pieces receive deterministic procedural animation and simple proximity-driven behavior in `main.gd`: optional `set_assets` `behavior` = `guard` (default), `patrol` or `idle`, validated by the native resolver. Guard dragons sense the nearest visible actor: far -> patrol orbit, within 8.5 m -> alert (turn toward actor, occasional fire-breath embers), within 4.2 m -> attack (faster/stronger wing flap, active fire-breath, elevated hover); patrol/idle behave without target tracking. Ambient butterflies/fireflies/ducks flee nearby actors and birds raise/flap faster when actors are near. Authored scene-level `creature_actions` can target a dragon set asset by its optional `id`: `move` (eased destination), `breath` (forced fire breath/facing), `roar`, `takeoff` and `land`, with validated non-overlapping time spans and bounds. They are still scene props, not registry actors; authored moves are direct eased trajectories (not obstacle pathfinding), and full combat/plot AI and creature rig action channels remain pending.

## Audio assets and provenance

`scripts/generate-audio-assets.py` creates deterministic original procedural SFX/music WAVs (`chime.wav`, `step.wav`, `loop.wav`) plus `provenance.json` (schema `cineforge.audio-provenance.v1`, author, seed, CC0-1.0 license declaration, source `original_procedural`, per-asset SHA-256/duration/sample format). Checked-in outputs live under `integrations/godot/demo/audio/generated/`; `--verify` checks hashes/format. No external samples or third-party audio are used. Scene `music`/`sfx` references are mixed/normalized by the render script; see [DIALOGUE.md](DIALOGUE.md).

## Pending

Additional asset formats, skinned/articulated meshes, collision geometry beyond navigation footprints, general mesh attachments, arbitrary mesh styles, and a persistent external asset library remain pending.

## Verification

Protected/unregistered creature capabilities live in `engine/creatures.hpp` (`default_creatures`/`find_creature`); resolver validation and `cineforge capabilities`/bridge `capability_manifest()` advertise the dragon behavior/action registry so unsupported creature actions/directives fail consistently. Native `character_factory_tests` and `asset_import_tests` cover recipe/import validation, registry behavior, accessory determinism/pivots, provenance and safe path/hash checks; `assets_tests` covers prop recipes including deterministic bounded `castle`/`dragon` parts and positive geometry/valid colors. `audio_pipeline_tests.py` verifies deterministic audio asset generation/provenance and tamper rejection. Godot `character_smoke.gd` verifies bridge results and actor attachment; rendered evidence is recorded in [EXPERIMENTS.md](EXPERIMENTS.md).
