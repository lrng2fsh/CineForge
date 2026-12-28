# Procedural environment details

`integrations/godot/demo/environment_fx.gd` adds original, bounded, deterministic ambient detail on top of the stage geometry and weather FX. Details are decorative only: they do not change collision, navigation, MovieIR, camera planning or the 30 fps contract.

## What gets added

| Detail | Count / placement | Motion | Styles |
|---|---|---|---|
| Clouds | 8 clusters orbiting the stage at y 9.5–13, radius 17–25; omitted indoors | Slow deterministic orbit + slight vertical bob | Voxel boxes; low-poly/cartoon flattened spheres |
| Flowers | 24 in forest/village/river stages, on the sides of the action corridor; river placement avoids the water strip | Gentle deterministic sway | Box stem/blossom (voxel), cylinder/sphere (low-poly/cartoon) |
| Stream ripples | 18 animated ripples per water stage part | Continuous flow along the water strip with wrap and subtle bob | Box (voxel), flattened sphere (low-poly/cartoon) |
| Ducks | 3 floating ducks on non-interior water strips | Slow drift, bob and tilt | Box/sphere/capsule bodies with beak |
| Birds | 6 circling birds at y 5.6–7.8; omitted indoors | Orbit with flapping wings | Box or sphere bodies/wings |
| Butterflies | 8 in day/dawn/dusk non-interior stages | Small deterministic flutter circles with wing flaps | Box/sphere wings in a small palette |
| Fireflies | 12 emissive points at night in non-interior stages (instead of butterflies) | Deterministic drifting orbital motion | Box/sphere with emissive flame material |
| Sky bodies | 1 procedural sun disc (day/dawn/dusk) or 1 moon + 20 stars (night); omitted indoors | Static sky decoration | Emissive boxes (voxel) or spheres (low-poly/cartoon) |

All details use the shared procedural material cache, cast no shadows, are created only from the existing stage metadata (`biome`, `time`, `weather`, parts, seed) and are hidden for the interior biome unless the scene has explicit water parts. Near-camera fireflies/butterflies (within 1.15 m of the camera) are hidden per frame so they cannot appear as giant foreground blobs in close-ups.

## Files and integration

- `main.gd` creates `EnvironmentFX` after stage/lighting setup and updates it each tick with the active camera.
- `environment_fx.gd` is included in the `render-story.ps1` dependency hash list, so cache keys invalidate when details change.
- `visual_smoke.gd` checks forest-day counts, mesh bounds, shadow-off, deterministic same-tick motion, tick animation, river ripples/ducks, night fireflies and interior omission.
- `examples/environment-showcase.json` renders three 4-second scenes: voxel forest day (clouds/flowers/birds/butterflies), low-poly river dawn (stream ripples/ducks/flowers) and cartoon forest night (fireflies/clouds/flowers).

## Local verification (2026-12-21)

- `visual_smoke.gd` and `character_smoke.gd` exit 0; 26/26 Release CTest targets pass.
- `render-story.ps1 -Story examples/environment-showcase.json -Preset preview -JobDir build/jobs/env-showcase2`: 3 clips, 360 frames, 640x360, decode OK, 378,330 bytes, elapsed 24.52 s; clip Godot CPU 1.61/1.72/1.82 ms/frame, GPU 0.84/0.77/0.82 ms/frame, sampled peak working set 150.1/138.9/141.6 MB.
- Sampled frames visually reviewed: white/grey clouds in day and dark night clouds; colored flowers in all three styles; river ripples and floating ducks; bird silhouettes; butterflies and night fireflies; near-camera firefly culling verified after the first review caught a giant foreground blob.

## Limits

- Clouds, birds, butterflies, fireflies and ducks are visual ambience, not interactive actors or MovieIR entities.
- Water remains a static stage slab with animated ripple overlays; there is no fluid simulation, shoreline foam physics or terrain erosion.
- Flowers are biome-restricted (forest/village/river) and interior scenes remain torch/interior-focused.
- No generative assets or external models are involved; all geometry/materials are procedural.
