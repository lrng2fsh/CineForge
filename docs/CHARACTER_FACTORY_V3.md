# Character Factory V3

**Status: complete as a locally verified prototype (2026-12-21).** P2 now includes the procedural character factory and dynamic role contracts, bounded authorized PNG/OBJ import with provenance and hash checks, and character voice-style handoff/provider-voice routing. Native, offline speech-routing, Godot smoke and graphical import evidence is recorded in [EXPERIMENTS.md](EXPERIMENTS.md). External speech-provider execution, audio mux and lip-sync remain P5 work and are not claimed as verified.

## Goals and non-goals

In scope (implemented and locally verified):
- Named character recipes keyed by stable actor IDs, with deterministic validation and in-memory registry behavior.
- Procedural variation: body height/build, outfit/hair/skin colors, supported accessories and role-driven planner defaults.
- Role-based joint and attachment contracts checked against the concrete voxel rig limits (head yaw +/-1.1 rad, head pitch +/-0.6 rad, head roll +/-0.5 rad, conservative torso limits and named hand sockets), now also enforced on compiled poses by the native core and the Godot adapter.
- Authorized project-local PNG texture and restricted OBJ mesh imports, with provenance/license fields, SHA-256 verification, canonical-root containment and strict size/geometry/parser limits. Unsupported formats and material/animation features fail explicitly.
- Character voice metadata handoff from appearances to dialogue lines, with line-level override, and language/provider voice resolution in the speech-preparation script. Legacy actor-ID voice maps remain supported; offline fake-provider tests exercise synthesis routing without network or provider credentials.
- Backward-compatible story JSON: existing `appearances` entries, colors and build remain valid, and recipes without accessories still emit exactly the seven legacy blocks in the same order.

Out of scope in current increments:
- Automatic 2D-to-3D generation, arbitrary image formats, network fetching, cloud asset storage, skinned/articulated mesh rigs, IK, and real external speech-provider execution/audio mux.

## Native recipe model

`engine/assets.hpp` keeps the existing `CharacterRecipe` fields and adds optional metadata with neutral defaults:
- `height` (0.5-3.0 m) and `build` (0.7-1.3); both must be finite, and base/accessory geometry is checked against bounded character dimensions.
- `role` (lowercase ASCII identifier, default `hero`), `voice` (`neutral`, `clear`, `deep`, `whisper`) and `accessories` (ordered list, at most 8 input entries, supported names only, duplicates removed while preserving first occurrence).
- Base colors `skin`, `shirt`, `pants`, `hair` (finite, each channel 0..1). Accessory colors are deterministically derived from the recipe colors with fixed mix/shade rules; there is no separate accessory color field yet.
- `asset_ref` and `asset_sha256` exist so future imported-asset references are validated and rejected explicitly instead of being ignored.

`AssetPart` now includes an `attach` pivot name (`head`, `torso`, `left_arm`, `right_arm`, `left_leg`, `right_leg`; hair attaches to `head`). `character_asset()` validates and normalizes the recipe, emits the legacy seven blocks first, then appends accessory blocks in normalized accessory order. Invalid height/build/colors/role/voice/accessories, unknown fields through the bridge, and out-of-bounds geometry are rejected.

A `CharacterRegistry` maps stable actor IDs to validated recipes (`std::map` for deterministic ordering). IDs are lowercase ASCII letters/digits/underscore, 1-32 characters; duplicate or malformed IDs and invalid recipes are rejected. `add()` normalizes before insertion and returns the stored recipe, `contains()`/`size()`/`all()` are read-only, and `at()` throws on an unknown ID. Stored recipes are never mutated during planning. The text planner builds its cast through this registry and emits `appearances` from it. The registry is currently an in-memory planning structure, not a persistent external character library.

### Role and rig contracts

| Role | Torso pitch limit | Head yaw limit | Head pitch limit | Head roll limit | Primary hand | Expressions |
|---|---|---|---|---|---|---|
| `guardian` | 0.15 rad | 0.80 rad | 0.50 rad | 0.40 rad | `right_hand` | available |
| `messenger` | 0.20 rad | 1.00 rad | 0.55 rad | 0.45 rad | `right_hand` | available |
| `warrior` | 0.30 rad | 1.00 rad | 0.55 rad | 0.45 rad | `right_hand` | available |
| `explorer` | 0.25 rad | 1.00 rad | 0.55 rad | 0.45 rad | `right_hand` | available |
| `hero`, `villager`, `zombie` | 0.35 rad | 1.10 rad | 0.60 rad | 0.50 rad | `right_hand` | available |
| unknown roles | 0.35 rad | 1.10 rad | 0.60 rad | 0.50 rad | `right_hand` | available |

`role_contract()` returns the role limits used by both validation and runtime enforcement. `validate_joint_request()` checks that requested torso/head joints are finite and within both the role contract and the concrete rig limit (minimum of the two), accepts an optional hand defaulting to the primary hand, and accepts only `left_hand`/`right_hand` attachment requests. `supported_rig_socket()` lists the named `rig_map` sockets (`left_hand`, `right_hand`, `left_arm`, `right_arm`, `left_leg`, `right_leg`). Requests for out-of-range joints, unsupported dual-hand or arbitrary sockets, non-finite values, malformed roles, or disallowed expression channels fail explicitly.

Dynamic enforcement:
- `ActorIR.role` (default `hero`) is validated as a lowercase identifier and propagated to `ActorSample.role`. The text planner carries each cast member's planned role into every scene's `MovieIR`.
- `apply_role_contract_pose()` runs on every compiled actor pose in `compile_movie()`. It clamps head yaw/pitch/roll and (when the actor is not downed) torso pitch to the smaller of the role limit and the rig limit. Scripted `downed`/fall/recover torso poses remain exempt so defeat animation is preserved.
- Gaze computation derives head yaw/pitch from the role limits and normalizes eye `gaze_x`/`gaze_y` against those same limits, so a guardian's head turns less than a hero's while the eyes still track the target as far as the role allows.
- If a future role disables expression channels, the five expression channels are zeroed in native compilation and the Godot face mapping ignores them.
- The Godot bridge `compile_scene()` parses the scene's `appearances` recipes through the same strict validator, maps role metadata onto each actor, rejects invalid roles/recipes, and returns each sample's `role`. The extension exposes `role_contract(role)` (empty dictionary for malformed identifiers) so the adapter uses the same limits.
- `main.gd` attaches the validated role and contract to each actor node; `combat_rig.gd` clamps head channels and upright torso pitch to that contract and preserves downed torso rotation in the renderer as a second line of defense.
- Roles currently differ only in these pose limits and metadata; per-role gait, arm, action-set, or combat timing differences are not implemented.

## Procedural accessories

Supported accessories are original voxel additions generated by the native core; no downloaded art is used:
- `hat`: `hat_brim` and `hat_crown` attached to the `head` pivot.
- `scarf`: neck wrap attached to the `torso`.
- `backpack`: rear torso block attached to the `torso`.
- `shoulder_pads`: symmetric `shoulder_pad_left` and `shoulder_pad_right` blocks attached to the `torso`.

Unknown accessory names, more than 8 input accessory entries, invalid colors or geometry outside bounded character dimensions are rejected. Accessory geometry and `attach` tags are included in the deterministic character asset output and mapped by role in Godot: head accessories share the neck/head pivot with the head, hair and face, while torso accessories are parented to the actor torso root. The head pivot carries yaw/pitch/roll and torso channels rotate the actor root, so accessories follow the same transforms. The base seven-part asset and its order remain unchanged for recipes without accessories; maximum output is 13 blocks (7 base + 6 accessory blocks).

## Authorized local asset import and provenance

Imports are restricted to files beneath `integrations/godot/demo/assets/characters`, and both the native verifier and bridge canonicalize paths before checking containment. There is no network-fetch path. Each typed reference requires a stable import ID, bounded non-empty author and license/provenance fields, a relative safe path, and a 64-character SHA-256 validation hash. The file is rehashed before parsing or rendering; the declared digest is not trusted as proof by itself.

Supported formats and hard limits:
- PNG textures only: 4 MiB file limit, at most 1024x1024 and 1,048,576 pixels, 8-bit supported color types, validated chunk sequence and CRCs. Texture bytes are loaded only after validation and applied using nearest filtering.
- Restricted static OBJ meshes only: 1 MiB, 4096 vertices, 8192 triangulated faces, finite bounded coordinates, safe positive indices and character-bounds checks. Only vertex/face geometry and a small set of non-executable structural directives are accepted.
- OBJ materials (`mtllib`/`usemtl`), animation/skinning, negative indices, unsupported directives and other file formats are rejected explicitly. No automatic 2D-to-3D conversion is attempted.

`is_safe_local_asset_path()` and `validate_local_asset_reference()` also define the path-shape rules:
- Relative local path only (max 240 chars, ASCII letters/digits/underscore/dot/hyphen/slash); reject absolute paths, drive-letter paths, backslashes, empty/`.`/`..` segments, duplicate slashes, URLs and network schemes.
- Require an explicit 64-character hexadecimal SHA-256 digest.

Typed `texture` and `mesh` reference objects are handled by the import verifier. The old flat `asset_ref`/`asset_sha256` fields remain explicitly rejected; they are not silently migrated or treated as equivalent. Provenance strings are required and bounded but are declarations, not an automated legal review; users remain responsible for confirming usage rights.

## Text planner and JSON compatibility

Existing appearance keys (`skin`, `shirt`, `pants`, `hair`, `build`) remain unchanged and are always emitted in the original order. Optional `height`, `role`, `voice` and `accessories` are emitted only when non-default (`height != 1.8`, `role != "hero"`, `voice != "neutral"`, non-empty accessories). The Godot bridge accepts this full allowlist and rejects unknown fields. Existing fixtures and documents without optional metadata keep their exact prior geometry and colors.

Planner role defaults added in this increment:

| Role | Defaults |
|---|---|
| `hero` | Cast palette shirt, default skin/pants/hair, build 1.0, height 1.8, neutral voice, no accessories |
| `zombie` | Preserved green skin/dark outfit, build 1.08, voice `deep`, no accessories |
| `villager` | Preserved brown shirt, build 1.12, neutral voice, no accessories |
| `guardian` | Blue-grey outfit, height 1.84, build 1.08, voice `deep`, accessories `shoulder_pads`, `scarf` |
| `messenger` | Orange shirt, height 1.70, build 0.94, voice `clear`, accessory `scarf` |
| `warrior` | Red shirt, height 1.86, build 1.10, voice `clear`, accessory `shoulder_pads` |
| `explorer` | Green shirt, height 1.74, build 0.98, neutral voice, accessories `hat`, `scarf`, `backpack` |

The grammar accepts any lowercase identifier as a role; roles without specific defaults use the cast palette and conservative contract defaults.

## Voice metadata and speech routing

The recipe `voice` defaults to `neutral` and accepts `neutral`, `clear`, `deep` or `whisper`. `dialogue.gd` copies the actor appearance style to each dialogue line unless that line supplies its own valid style. `scripts/synthesize-dialogue.py` resolves `styles[style][language][provider]` first, then falls back to the backward-compatible `actors[actor_id][language][provider]` route. Legacy top-level actor-ID maps continue to work. Missing routes and unsupported styles fail before synthesis; the selected style is retained in the output MovieIR. Offline tests substitute a fake WAV provider and do not call Piper/OpenAI or use credentials/network.

## Verification

- Native: all 21 Release CTest targets pass, including `asset_import_tests` for PNG/OBJ success and malformed, unsafe, oversized and digest-mismatch rejection, plus existing character-factory compatibility and role-contract coverage.
- Offline speech: Python unit tests exercise style-first and legacy actor-ID provider routing, dialogue-level override, MovieIR handoff, output audio/amplitude metadata, and missing-route failure before synthesis.
- Godot headless: `character_smoke.gd` checks strict bridge validation, authorized-root containment, import verification/payload mapping and rejection cases; it also checks procedural compatibility, role enforcement and import builder placement. `visual_smoke.gd` checks appearance-to-dialogue voice handoff and unsupported-style rejection. Both pass with the current Windows extension; known dummy-renderer null-mesh stderr is benign.
- Graphical: existing procedural and role-contract fixtures remain green. The import fixture renders the checker PNG texture and imported OBJ badge in a 360-frame/12-second 1280x720/30-fps MP4, probes and decodes successfully, and was visually reviewed. Evidence and known limits are recorded in [EXPERIMENTS.md](EXPERIMENTS.md).

## Known limitations

- Import is limited to PNG textures and restricted static OBJ meshes; no other formats, OBJ materials, animation/skinning, network retrieval or 2D-to-3D conversion.
- Accessories are fixed procedural primitives, not general mesh attachments; colors are derived rather than user-selectable per accessory.
- Role contracts currently enforce only head channels, upright torso pitch and expression-channel allowance; they do not vary gait, arms, action availability or combat timing by role yet.
- Voice style resolves to configured provider voices, but actual Piper/OpenAI execution, end-to-end audio mux, timbre quality and phoneme/viseme lip-sync are not verified here.
- The registry is not yet exposed as an external character library or authoring UI.
