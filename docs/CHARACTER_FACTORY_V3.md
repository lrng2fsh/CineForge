# Character Factory V3

**Status: in progress.** The first procedural increment is implemented and locally verified (2026-12-21): named recipes and registry, procedural variation/accessories, role/rig contracts, backward-compatible appearance JSON, bridge/planner integration, and explicit rejection of imported asset references. Authorized image/texture and mesh import with a provenance-aware loader remains deferred, so the full P2 milestone is not complete. See [EXPERIMENTS.md](EXPERIMENTS.md) for measured evidence.

## Goals and non-goals

In scope for the first increment (implemented):
- Named character recipes keyed by stable actor IDs, with deterministic validation and in-memory registry behavior.
- Procedural variation: body height/build, outfit/hair/skin colors, supported accessories and role-driven planner defaults.
- Role-based joint and attachment contracts checked against the concrete voxel rig limits (head yaw +/-1.1 rad, head pitch +/-0.6 rad, head roll +/-0.5 rad, conservative torso limits and named hand sockets).
- Safe local-reference path/digest validation and explicit rejection of imported or external asset references. Loading imported assets remains deferred until a provenance-aware loader is implemented and tested.
- Voice-pattern metadata stored for future speech integration; no synthesis provider is required or claimed here.
- Backward-compatible story JSON: existing `appearances` entries, colors and build remain valid, and recipes without accessories still emit exactly the seven legacy blocks in the same order.

Out of scope for this increment:
- Automatic 2D/image-to-3D generation, arbitrary texture/mesh/image loading, network fetching, cloud asset storage, skinned/articulated mesh rigs, IK or voice synthesis.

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

`role_contract()` returns static capability metadata. Head limits mirror the actual clamped head pose channels; `kRigTorsoPitchLimit = 0.35` is a conservative validation bound for upright roles, not a runtime clamp applied to scripted downed/fall poses. `validate_joint_request()` checks that requested torso/head joints are finite and within both the role contract and the concrete rig limit (minimum of the two), accepts an optional hand defaulting to the primary hand, and accepts only `left_hand`/`right_hand` attachment requests. `supported_rig_socket()` lists the named `rig_map` sockets (`left_hand`, `right_hand`, `left_arm`, `right_arm`, `left_leg`, `right_leg`). Requests for out-of-range joints, unsupported dual-hand or arbitrary sockets, non-finite values, malformed roles, or disallowed expression channels fail explicitly. These contracts are validation metadata only in this increment: the planner and animation compiler do not yet consult them to restrict authored actions, and the renderer still clamps actual pose channels as before.

## Procedural accessories

Supported accessories are original voxel additions generated by the native core; no downloaded art is used:
- `hat`: `hat_brim` and `hat_crown` attached to the `head` pivot.
- `scarf`: neck wrap attached to the `torso`.
- `backpack`: rear torso block attached to the `torso`.
- `shoulder_pads`: symmetric `shoulder_pad_left` and `shoulder_pad_right` blocks attached to the `torso`.

Unknown accessory names, more than 8 input accessory entries, invalid colors or geometry outside bounded character dimensions are rejected. Accessory geometry and `attach` tags are included in the deterministic character asset output and mapped by role in Godot: head accessories share the neck/head pivot with the head, hair and face, while torso accessories are parented to the actor torso root. The head pivot carries yaw/pitch/roll and torso channels rotate the actor root, so accessories follow the same transforms. The base seven-part asset and its order remain unchanged for recipes without accessories; maximum output is 13 blocks (7 base + 6 accessory blocks).

## Safe asset references and provenance

This increment accepts only procedural geometry. `is_safe_local_asset_path()` and `validate_local_asset_reference()` define and test the preparation rules for future local references:
- Relative local path only (max 240 chars, ASCII letters/digits/underscore/dot/hyphen/slash); reject absolute paths, drive-letter paths, backslashes, empty/`.`/`..` segments, duplicate slashes, URLs and network schemes.
- Require an explicit 64-character hexadecimal SHA-256 digest.

Recipe validation then rejects any non-empty `asset_ref`/`asset_sha256`: a digest without a reference fails with `asset digest requires an asset reference`, and a well-formed reference fails with `imported character assets are not supported: <path>`. The Godot bridge recognizes `asset_ref`/`asset_sha256` in its recipe allowlist, validates types, and returns an empty block list on rejection; it also rejects unknown recipe fields. The renderer reports an invalid actor recipe and exits non-zero instead of silently falling back. No network path exists in this increment.

Requirements before enabling a future loader:
- Only relative local paths under an authorized project asset root; reject traversal, absolute/drive paths, URLs and network schemes.
- Require an explicit SHA-256 digest and provenance/license record before loading; never fetch external URLs automatically.
- Reject unsupported formats and size/part limits instead of ignoring fields.
- Treat external URLs as opt-in future work only.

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

## Verification

- Native: `character_factory_tests` is registered as the 20th CTest target and covers legacy seven-part compatibility, height/build/color scaling, accessory ordering/determinism/pivot mapping and bounds, role contract limits, joint/attachment rejection, strict recipe validation, safe path/digest validation, registry behavior and planner role defaults/JSON determinism. `ctest --test-dir build/core-release -C Release` passes 20/20.
- Godot headless: `character_smoke.gd` checks bridge output/order, deterministic accessories, duplicate normalization, invalid recipe rejection, builder placement of head/torso accessories and head-pivot motion via the staged extension. `visual_smoke.gd`, the default demo and all checked-in and independent fixtures pass; `.github/workflows/godot.yml` runs the character smoke on Linux and Windows plus a headless `examples/character-factory.json` scene smoke.
- Graphical: `examples/character-factory.json` (dusk village, Kael the warrior and Mira the explorer) and an independent 12-second interior/day prompt (Brann the guardian, Tessa the messenger) rendered, probed, decoded and sampled; a short back-view check confirms hat, scarf and backpack placement on Mira. Results, timings, frame paths and limits are recorded in [EXPERIMENTS.md](EXPERIMENTS.md).

## Known limitations

- No image/texture/mesh import or 2D-to-3D conversion is implemented; only safe validation/rejection of references is present.
- Accessories are fixed procedural primitives, not general mesh attachments; colors are derived rather than user-selectable per accessory.
- Role contracts are static validation metadata, not dynamically enforced on every authored action; actual animation still relies on rig channel clamps.
- Voice metadata is stored only; speech synthesis, timbre routing and audio are not implemented here.
- The registry is not yet exposed as an external character library or authoring UI.
