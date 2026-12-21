# Procedural asset factory

Native recipes produce semantic voxel parts with bounded dimensions and material colors. All geometry is original and procedural; recipes are deterministic for the same validated input, and unknown kinds or invalid parameters are rejected.

## Characters

`engine/assets.hpp` turns a `CharacterRecipe` into semantic parts consumed by the Godot adapter:
- Legacy fields: `skin`, `shirt`, `pants`, `hair` (RGB in 0..1) and `build` (0.7-1.3); base height is `height` (0.5-3.0, default 1.8).
- Optional metadata: `role` (lowercase identifier, default `hero`), `voice` (`neutral`, `clear`, `deep`, `whisper`) and `accessories` (ordered, deduplicated subset of `hat`, `scarf`, `backpack`, `shoulder_pads`).
- Output: the original seven blocks in their original order (`head`, `torso`, `left_arm`, `right_arm`, `left_leg`, `right_leg`, `hair`) plus at most six deterministic accessory blocks (13 total), each with an `attach` pivot (`head` or `torso`).
- `CharacterRegistry` stores validated recipes by stable actor ID and rejects malformed/duplicate IDs. Role contracts and joint/attachment validation live alongside the recipe model; see [CHARACTER_FACTORY_V3.md](CHARACTER_FACTORY_V3.md).
- `asset_ref`/`asset_sha256` fields are parsed and validated for safe relative-path shape and 64-hex digest, then rejected because imported assets are not supported yet.

Godot builds animated rigs from the optional scene `appearances` dictionary keyed by actor ID. Head accessories (hat, hair, face) share the neck/head pivot; scarf, backpack and shoulder pads attach to the torso root, so height variation and head/torso motion stay aligned. Existing appearance JSON with only color/build keys remains valid. Unknown fields, unsupported accessories, malformed values and unsupported asset references fail explicitly instead of being ignored.

## Props and buildings

Furniture and building recipes support `table`, `chair` and a simple open-front `house` shell; `layout_set` places bounded requests with a seed and extent. Inputs are bounded and unknown kinds are rejected.

## Pending

Image/texture and mesh import, provenance/license enforcement for user assets, collision geometry beyond navigation footprints, general mesh attachments, arbitrary mesh styles and a persistent external asset library remain pending. Imported asset references are currently rejected rather than loaded.

## Verification

Native `character_factory_tests` covers recipe validation, registry behavior, accessory determinism/pivots and safe reference rejection; `assets_tests` covers existing prop recipes. Godot `character_smoke.gd` verifies bridge results and actor attachment, while `examples/character-factory.json` and an independent generated fixture are rendered and reviewed; commands and results are recorded in [EXPERIMENTS.md](EXPERIMENTS.md).
