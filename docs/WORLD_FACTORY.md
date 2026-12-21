# World Factory V2
Original procedural voxel stages generated in the renderer-independent C++20 core, brought to Godot as bounded collections of colored primitive geometry, props and lights. No asset downloads or generative models are required. The original forest demo is preserved for documents without a world recipe.

## Generate a multi-location movie on Windows
From the CineForge repository root:
```powershell
git switch feature/asset-factory
git pull
Set-ExecutionPolicy -Scope Process Bypass
& .\scripts\generate-windows.ps1 -Prompt 'Scene in village named haven at dusk. A zombie meets a hero. The hero draws a sword. The hero strikes the zombie. Scene in forest at night. Hero says "I have to find shelter!". Scene in river at dawn with fog. Hero waves. Scene in mountain at day. Hero walks right. Scene in interior named lodge at night. Hero waits. Scene in village named haven at day. Hero says "Home again!"' -Duration 24 -Godot 'C:\work\dev\tools\Godot_v4.3-stable_win64_console.exe'
```
Output: `build/story/movie.mp4`. The first run after updating must rebuild the GDExtension (do not use `-SkipNativeBuild` until the updated native DLL has been staged). `-PlanOnly` creates `build/director/story.json` without requiring Godot/FFmpeg.

## World recipe
```json
{"world":{"biome":"village","seed":2286920591,"time":"dusk","fog":false}}
```
The JSON field is optional; a missing recipe uses legacy forest/seed 42/day. Valid biomes are forest, village, mountain, river, desert and interior. Seed is a nonnegative 32-bit integer. Time is day, dawn, dusk or night. Fog is a boolean applied to outdoor stages. Optional `weather` is `clear` (default), `rain` or `snow`; weather changes renderer FX only and does not alter stage geometry/navigation. Unknown biome/time/weather and malformed known fields fail validation.

The text grammar is `Scene in village named haven at dusk with fog.` or `Scene in forest at night with rain.` / `with snow` (weather tokens may be combined, e.g. `with fog snow`). The location name, time and weather modifiers are optional (in that order). A new header after action clauses starts another scene; `Next scene.` inherits the location and lighting. Reusing a location name with the same biome reproduces the layout via a stable seed; changing its biome is rejected. Lighting changes do not affect geometry. On changing locations, actors are placed back in the central stage corridor, while explicit appearances, sword equipment and downed state stay with the cast. Revisits restore that location's last actor positions/facing and unowned dropped-object positions via the native story resolver; lighting may change independently. Consecutive scenes in the same location retain actor and object state.

## Environments
- Forest: existing tree/rock style and deterministic seeded variants.
- Village: original stepped-roof houses, doors, decorative windows, central path and two torch lights.
- Mountain: layered stone massifs with pale snowy caps, rocks, open central stage.
- River: blue water strip, light ripple bars, banks and distant trees; conservative native navigation exclusion for the water.
- Desert: sand ground and center path, three stepped sandstone mesas behind the stage, two original voxel cacti and distant rocks with conservative obstacles outside the action corridor.
- Interior: open-front timber room, floor, back/side walls, tables, decorative windows and torch lights.
- Weather FX: `rain` adds 48 bounded shadowless rain streak boxes; `snow` adds 36 bounded shadowless snow cubes. Positions are deterministic from tick, particle index and world seed (no RNG/time dependence); `clear` adds none. See [VISUAL_STYLE.md](VISUAL_STYLE.md).

The core generates stage parts and obstacles together. The MovieIR compiler uses that stage for routing and existing prop-based camera obstruction scoring. Most structural pieces are deliberately behind the action corridor; the camera does not yet perform mesh-aware collision checks. Stages have bounded primitive counts, designed for the current Compatibility renderer. Time-of-day is a per-scene lighting preset, not a continuous solar simulation. Fog is ordinary renderer-dependent distance fog; flames and water are stylized static geometry, not fluid or particle simulations. Indoor stages have no ceiling/front wall for camera access.

## Verification
Native tests cover all six biomes and multiple seeds, legacy forest compatibility, deterministic geometry, navigation corridor clearance, forbidden structural/water paths, scene continuity, lighting independence and serialization. Godot visual smoke tests inspect day/night/fog properties and torch emission. The checked-in six-scene `examples/world-story.json` is replayed headlessly on Linux and Windows adapter CI; `examples/continuity.json`, `examples/entry-exit.json`, `examples/desert-crowd.json` and `examples/weather-fades.json` add probed/decoded graphical passes recorded in [EXPERIMENTS.md](EXPERIMENTS.md). Broader GPU performance measurements remain open.
