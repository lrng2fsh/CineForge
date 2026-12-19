# Procedural world milestone
First native slice: seeded tree and rock placement, bounded world extent, central movement corridor, deterministic PRNG mapping. No imported assets. Next: expose props through GDExtension, create style-specific geometry, add spatial collision checks, terrain and multi-actor choreography. The corridor is a prototype constraint, not a general navigation system. Tests cover reproducibility and bounds; visual output not yet verified.

## Godot integration
The native bridge now exposes generate_world(seed, count, extent). The demo builds voxel trees and rocks from returned prop descriptors, validates count, repeatability and corridor bounds, and renders the existing walking timeline in the generated environment. Demo defaults: seed 42, 32 props, extent 8. These are smoke-test inputs, not story rules. Prop overlap and camera occlusion remain unresolved; actual rendering and CI verification pending.
