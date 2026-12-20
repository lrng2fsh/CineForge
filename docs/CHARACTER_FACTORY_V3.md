# Character Factory V3

**Status: Planned (2026-12-20)**. A reusable character definition system enabling distinct, parameterized character recipes with role-based joint/attachment contracts and safe asset import paths. Introduces explicit dependency tracking for geometry/texture/mesh sources without automatic 2D→3D conversion before testing.

---

*Specification source: docs/CHARACTER_FACTORY_V3.md | Branch: feature/asset-factory | Commit: pending*

## Overview

Character Factory V3 defines a **recipe-based character system** where each character is specified by:
- A named recipe defining base attributes (role, skin tone, height class)
- Variation parameters (outfit colors, accessory selections)
- Role-based joint/attachment contracts mapping to semantic rig channels
- Authorized import references for geometry and texture sources
- Consistent voice/auditory identifiers

The system operates **without automatic 2D-to-3D geometry conversion** until proven safe. All imported assets use explicit local paths or verified URLs with dependency metadata tracking.

## Requirements (P2)

From roadmap exit criteria:
1. **Distinct reusable character recipes** - Parameterized templates for consistent character generation
2. **Outfit/accessory variation** - Composable layer system with color/size selection
3. **Role/joint/attachment contract** - Explicit mapping between character roles and rig channels (hand attachment, torso lean, head behavior)
4. **Safe image reference/texture import** - Authorized URLs or local paths with provenance tracking
5. **Consistent IDs and voice** - Unique identifiers matching animation targets; vocalization patterns per role
6. **Do not promise automatic 2D-to-3D geometry** unless tested

## Character Recipe Structure

### Base recipe (C++/JSON)

```json
{
  "id": "char_001",
  "name": "Guardian",
  "role": "guardian",
  "skin_tone": "beige",
  "height_class": "tall"
}
```

### Variation extension

```json
{
  "recipe_id": "char_001",
  "base_name": "Guardian Alpha",
  "outfit_color": "#FF5500",
  "accessories": ["hilt_of_stars"],
  "voice_pattern": "deep_rumble"
}
```

### Role-based joint/attachment contract

| Role | Joint constraints | Attachment rules | Priority over gait |
|------|------------------|------------------|--------------------|
| guardian | torso lean ±0.15 rad, head yaw ±0.8 rad | hand attached to forearm pivot only | moderate |
| messenger | head look within 60°, expression channel enabled | hand attachment optional (speech-dependent) | low |
| warrior | torso lean ±0.3 rad, hand grip detection | dual-hand possible; sword attachment via combat_rig mapping | high |
| explorer | head pitch ±1.0 rad, arm swing independent of gait | single hand attachment with tool support | low |

## Import Reference Format

### Safe asset references (local-first)

```json
{
  "geometry_source": {
    "type": "local_path",
    "base_mesh": "assets/chars/base_morph.glb",
    "variant_map": ["outfit_color.png", "hilt_of_stars.glb"],
    "validation_hash": "sha256:abc123..."
  },
  "texture_source": {
    "type": "local_path",
    "material": "assets/materials/skin_texture.zip"
  }
}
```

### Authorized external reference (opt-in only)

```json
{
  "geometry_source": {
    "type": "verified_url",
    "url": "https://storage.cineforge.example/assets/chars/",
    "allowed_paths": ["*morf*.glb"],
    "expiry": "2027-12-31",
    "hash_verification": true
  },
  "warning": "External import: verify URL validity before use. No automatic conversion from 2D to 3D."
}
```

## Dependency Tracking

Each imported asset carries provenance metadata:

| Field | Purpose | Format |
|-------|---------|--------|
| `import_id` | Unique trackable reference | `"geom_char_001_outfit_alpha"` |
| `source_type` | local_path, verified_url, or none | string enum |
| `validation_hash` | SHA-256 of asset bundle for integrity | hex string |
| `requires_anim_support` | Whether geometry expects pose channel binding | true/false |
| `version` | Asset schema version | integer |

### Dependency graph (C++ struct)

```cpp
struct AssetBundle {
  std::string import_id;
  std::string source_type;           // local_path | verified_url
  std::string validation_hash;       // SHA-256 hex
  bool requires_anim_support;        // needs pose channel mapping
  int version;                       // schema version
  
  // Asset references
  std::string geometry_path;         // relative to session root
  std::string texture_path;          // material/texture source
};

struct CharacterRecipe {
  std::string id;                    // "char_001"
  std::string name;                  // "Guardian"
  Role role;                         // enum: guardian, messenger, warrior...
  SkinTone skin_tone;               // string enum
  HeightClass height_class;          // string enum
  
  // Variation parameters
  Color outfit_color;                // hex or RGBA tuple
  std::vector<std::string> accessories;
  VoicePattern voice_pattern;        // string enum or ID reference
  
  // Import tracking
  AssetBundle geometry_asset;        // validated and immutable
  AssetBundle texture_asset;         // validated and immutable
  
  // Rig compatibility
  bool supports_rig_channels;        // true if animation engine compatible
  std::vector<JointConstraint> joint_constraints;
};
```

## Implementation Requirements

### C++ Core (native renderer)
- **CharacterRegistry**: Map `RecipeID` → canonical character definition
- **Recipe parser**: JSON loader with validation against schema
- **Joint constraint validator**: Precheck if rig supports required attachment points
- **Import verifier**: Validate local paths exist; verify hash for external URLs

### Godot Adapter
- `CharacterDefinition`: Struct wrapper exposing variation API
- `rig_channel_mapping`: Map role-based constraints to pose channels
- Import validation in GDScript before asset loading

### Validation Gate
- Reject recipe if joint/attachment contract exceeds rig capabilities
- Fail fast on invalid local path (path not found)
- Warn on external URLs without hash verification enabled

## Test Fixtures & Evidence

### Native tests (CTest targets to create)
1. `test_character_registry_creation` - Recipe loading from JSON
2. `test_joint_constraint_validation` - Rig capability precheck
3. `test_asset_import_verification` - Hash validation on import
4. `test_role_channel_mapping` - Guardian/messenger/warrior channel compatibility

### Godot smoke tests
1. `test_varient_character_generation` - Outfit/accessory composition
2. `test_rig_attachment_points` - Pose channel mapping to geometry pivots
3. `test_voice_pattern_assignment` - Voice pattern per role

### Evidence recording
- Record successful recipe creation for each test
- Document joint constraint vs rig compatibility outcomes
- Track import validation steps (local existence, hash verification)

## Known Limitations

1. **No automatic 2D-to-3D geometry conversion** - Must use explicit 3D asset sources or proven 2D→3D pipelines tested for this milestone
2. **Asset variety limited to local/verified paths** - No arbitrary cloud imports until trust model expanded
3. **Voice requires external synthesis provider** (e.g. Piper) integrated in later phase
4. **Joint constraints are static** - Cannot dynamically override rig capability checks mid-generation

## Future Enhancements (deferred to P3/P4)

- [ ] Dynamic asset streaming from external sources with hash verification
- [ ] 2D sketch → 3D geometry pipeline (requires safety review before testing)
- [ ] Procedural mesh generation matching character height/skin class
- [ ] Voice synthesis integration with lip-sync approximation
- [ ] Role learning via observation of existing character animations

## Related Milestones

| P1 | Animation Engine V3 - Provides pose channel definitions, rig mapping, and deterministic motion intent |
|---|---|
| P0 | Local verification complete - Native tests pass, demo/render separation verified |
| P3 | Scene/world continuity - Character IDs will be resolved against world state |
