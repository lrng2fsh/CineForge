# CineForge — Codex development handoff

**Snapshot date:** 2026-12-21

**Repository:** https://github.com/lrng2fsh/CineForge  
**Development branch:** `feature/asset-factory`  
**Last verified baseline:** P9 Creator-facing workflow and challenge benchmarks locally verified as a prototype; P0-P4/P6-P9 complete and P5 local slices delivered with external-provider items deferred. See `docs/EXPERIMENTS.md` for measured evidence and remaining limits.

**P5 revisit note (deferred):** Revisit P5 once external inputs are available: a permitted installed Piper executable + voice model, an authorized OpenAI key/network allowance, and a validated Hmong provider voice/model plus native-speaker review. Do not claim real provider execution, Hmong support or phoneme-exact lip-sync until those are verified and recorded in EXPERIMENTS.md.

**Current task:** P9 local prototype gates are complete; all planned roadmap priorities P0-P9 are done as locally verified prototypes. Remaining work is follow-up quality/refinement (dialogue bubble clamping, actor/limb-aware close-up occlusion repair, P5 external-provider revisit when inputs are available, direct VRAM instrumentation and cold-build statistics). P0-P9 local slices remain as recorded; no verified external speech-provider execution, live model endpoint or VRAM measurement is claimed.
**Suggested Codex setting:** GPT-6.2 Sol / Medium; use narrower/lower-cost models for well-bounded tasks, escalate for difficult native/renderer issues. The user wants autonomous development, not repeated permission requests or manual pulls/renders for each safe iteration.

## 1. Product intent
Create an autonomous local cinematic studio that turns text into original procedural animated films. Start with voxel adventures (not a recreation of a particular game's assets); transition to low-poly and eventually 3D cartoons. The user should be able to describe a story, specify characters (eventually reference images and user-owned assets), duration, language and style, and receive an editable story/scene plus MP4. No generative video model. An LLM is optional for planning/translation, not required for deterministic animation or rendering.

The user's Windows machine has approximately 6 GB VRAM and Godot under `C:\work\dev\tools`. The original demo, Animation V3 fixtures and P2 character/import fixtures have local graphical evidence; see `docs/EXPERIMENTS.md`. Preserve the working 720p/30-fps baseline and avoid performance claims without measurements.

## 2. Implemented versus incomplete
| Area | Present | Limits / next work |
|---|---|---|
| C++20 core | Fixed-tick MovieIR, capability registry (17 built-ins incl. presence/head gestures), validation, pose/motion/presence compiler | Small action vocabulary, navigation and movement constraints; no generic physical simulation |
| Windows integration | Separate MSVC Debug/Release native builds, Godot 4.3 adapter, isolated render job dirs/lock, manifest hashes, cache/resume, preview/final presets, exact ffprobe/decode validation, release packaging | Direct VRAM instrumentation and cold clean-build statistical benchmarking remain refinements |
| Text director | Versioned story schema, capability manifest CLI/bridge, constrained grammar with normalization/compound decomposition/aliases/objects/presence/gestures, native validate-script diagnostics, Local/ChatCompletions/ActionFile adapters, bounded remote repair | Max 8 actors, 128 clauses, 2–300 sec, sequential beats and centralized movement; live external endpoint optional/unverified; plan repair limited to formatting + one validator-error retry |
| Characters | Original procedural body in voxel/low-poly/cartoon style providers sharing one semantic rig, colors/build/hair/accessories, named recipes, role contracts, expressive face, motion and gaze; authorized bounded PNG texture/restricted OBJ imports with provenance/hash checks | No skinned/articulated mesh import, IK, automatic 2D-to-3D conversion or broad asset-format support; terrain/faces/swords/objects still share primitive geometry |
| Combat | Draw original sword, strike, authored block/dodge exchanges, recoil, wide shot, equipment continuity | Non-graphic authored outcomes, not collision/health simulation; dodge is a visual offset; no weapon alternatives or synchronized audio |
| Worlds | Forest/village/mountain/river/desert/interior, named stable seed, day/dawn/dusk/night, fog, clear/rain/snow weather FX, deterministic torch ember/smoke FX, static water, scene fades/tints; ambient clouds/flowers/stream ripples/ducks/birds/butterflies/fireflies (bounded, deterministic, shadowless, near-camera culled); revisits restore continuity | No continuous solar simulation, physics water, full terrain traversal/interior enclosure or arbitrary world-state variables |
| Objects | Pickup/drop/exchange, initial ownership, attachment, planner object grammar and cross-scene/revisit persistence | Arm/object visual framing and richer object kinds still limited; ownership is event-driven, not a full inventory system |
| Camera | Action-aware automatic shot scoring, editable shot distance/height/side/blend/repair, downed/hidden framing checks, prop + stage-obstacle occlusion repair, optional explicit-shot repair, 5-tick shot-bounded temporal stabilization | Need tension-driven pacing scoring, swept/mesh occlusion and longer editorial continuity |
| Story | Native JSON resolver as single continuity source; per-location actor facing/position/visibility and dropped-object state; owned objects travel across locations; planner casts up to eight, enter-exit presence/slide/gait and cross-scene hidden state; named reproducible worlds incl. desert | No arbitrary narrative variables; hand-authored slide intersections are tick-sampled; final movie duration/stream validation remains limited |
| Dialogue and speech | Bubbles/audio/none toggles, localized dialogue, character styles/provider routing, language registry + Hmong feasibility gate, normalized WAVs, text-derived approximate visemes + amplitude mouth shapes, original music/SFX generator+provenance, explicit per-clip loudnorm/48k stereo AAC mux | Real Piper/OpenAI execution unverified (no executable/models/API key); Hmong provider/native-speaker review pending; lip-sync approximate not phoneme-exact; no automatic translation |
| Output | Multi-scene isolated jobs (`build/jobs/<id>`), per-clip MP4 + metadata, explicit mixed/normalized 48k stereo AAC, concat, dependency-complete cache/resume, exact ffprobe/decode validation, manifests and release zip; CLI creator workflow (`story-info`, `story-edit`, `studio.ps1`), libraries and 20-story challenge benchmark | Direct peak VRAM query, cross-machine cold-build benchmark statistics, actor-aware close-up occlusion and bubble edge clamping remain refinements |
| Art direction | Original procedural voxel default plus validated low-poly and 3D-cartoon style providers (`visual_style`, `-VisualStyle`), shared semantic rig/import contract, identical camera/animation samples across styles; original character/world/style libraries | Shared primitive terrain/faces/sword/objects, no skinned rig import/IK/LODs or style-specific lighting; style not yet in text grammar; benchmark contact sheets show occasional bubble edge clipping and close-up actor occlusion; only ingest owned/licensed assets |
| Creator workflow | `scripts/studio.ps1` library/new/preview/edit/render commands, native `story-info`/`story-edit`, `library/*.json`, `benchmarks/challenge-20.json` + `benchmark-challenges.ps1` report/contact sheets | No GUI yet; library workflow is PowerShell/CLI; full 60s sweep measured at preview 640x360, final 720p spot checks separate; P5 real speech providers unverified |

## 3. Evidence at snapshot
- P0 (2026-12-19): all 16 native tests are registered in `CMakeLists.txt` and passed via `ctest -C Release` (16/16, 0.24 s) on Windows/MSVC. `navigation_tests` uses explicit returns so Release assertions are not stripped. Duplicate `world.yml` was removed after CI CTest consolidation.
- P0 local adapter/renders (Windows, Godot 4.3, GTX 1060/Compatibility): headless `visual_smoke.gd`, default demo, navigation, combat and all six world-story scenes exit 0. Graphical legacy demo (121 frames, 1280×720, 30 fps, 4.033 s), combat example (450 frames, 15.000 s) and six-scene world story (720 frames, 24.000 s video) all decoded with exit 0; AVI/MP4 streams and sampled frames reviewed. `movie.json` hash restored. `main.gd` now forces 1280×720 in `_ready` so RDP/small desktops cannot clamp movie output; do not re-add the abandoned frame-0-in-`_ready` change, which drops one frame per clip.
- CI on `f42cf11`: C++ CI (Linux/macOS/Windows-2022), Procedural world tests and Godot adapter (Linux + Windows Release and Debug) all completed successfully.
- P2 local evidence (2026-12-21): 21 Release CTest targets pass, offline fake-provider voice-routing tests pass, Godot character/visual smokes pass, and the authorized PNG/OBJ import fixture renders to a probed/decoded 360-frame 720p/30 MP4 with visible texture and mesh. `movie.json` hash remained `57235A0E...9A85`. Details and exact limits are in `docs/CHARACTER_FACTORY_V3.md` and `docs/EXPERIMENTS.md`.
- P3 continuity/object slice local evidence (2026-12-21): 22 Release CTest targets passed (`story_document_tests` added), including resolver continuity/ownership/navigation rejection coverage; Godot character/visual smokes passed with owner-follow/drop checks; `examples/continuity.json` rendered through the native resolver to a probed/decoded 360-frame 1280x720/30 fps H.264+AAC MP4 (12.000 s video / 12.021 s container). `movie.json` hash remained `57235A0E...9A85`.
- P3 cast-presence slice local evidence (2026-12-21): 23 Release CTest targets pass (`presence_tests` added); enter/exit capability, visibility/4 m slide/gait, hidden-target/object/action rejection, planner presence grammar and cross-scene hidden-state validation covered; Godot smokes pass with bridge `visible`/`presence_x` and renderer mapping checks; `examples/entry-exit.json` rendered and graphically reviewed (hidden before enter, slide in/out without crossing another actor, absent in river, re-entry restores forest state) to a probed/decoded 360-frame 1280x720/30 fps MP4 (12.000 s video / 12.021 s container, 521,323 bytes). `movie.json` hash remained `57235A0E...9A85`.
- P3 completion slice local evidence (2026-12-21): 24 Release CTest targets pass (`gesture_tests` added; `stage_tests`, `text_director_tests`, `presence_tests`, `capabilities_tests` extended). Added nod/shake head gestures (17 registry built-ins), eight-actor planner casts with adaptive spacing, new desert biome, tick-sampled slide intersection rejection for hand-authored scenes, and `examples/desert-crowd.json`; extension rebuilt, headless smokes pass, and the 8-actor dusk desert fixture rendered to a probed/decoded 360-frame 1280x720/30 fps H.264+AAC MP4 (12.000 s video / 12.021 s container, 184,514 bytes) with sampled frames reviewed. `movie.json` hash remained `57235A0E...9A85`. See `docs/EXPERIMENTS.md`.
- P4 shot-planning/framing/occlusion slice local evidence (2026-12-21): 24 Release CTest targets pass with extended `shots_tests`, `director_tests` and `composition_tests`; Release extension rebuilt/staged; Godot smokes pass including bridge custom shot framing and invalid-range checks; `examples/cinematics.json` rendered through the native resolver to a probed/decoded 360-frame 1280x720/30 fps H.264+AAC MP4 (12.000 s video / 12.021 s container, 1,186,472 bytes). Automatic action shots (medium Ada/close Ben) and explicit custom close framing were reviewed; enabling `repair` on the forest close shot removed the blocking tree from the subject. `movie.json` hash remained `57235A0E...9A85`. See `docs/EXPERIMENTS.md`.
- P4 fade/weather slice local evidence (2026-12-21): 24 Release CTest targets pass with extended `movie_ir_tests`, `stage_tests`, `story_document_tests`; extension rebuilt/staged; Godot smokes pass including bridge fade metadata/invalid-overlap rejection and deterministic weather FX; `examples/weather-fades.json` rendered through the native resolver to a probed/decoded 360-frame 1280x720/30 fps H.264+AAC MP4 (12.000 s video / 12.021 s container, 1,428,179 bytes). Reviewed samples show tinted fade-in/out, night rain, and dawn snow at bounded shadowless counts. `movie.json` hash remained `57235A0E...9A85`. See `docs/EXPERIMENTS.md`.
- P4 final slice local evidence (2026-12-21): 24/24 Release CTest targets pass (composition stabilization/cut tests added); extension rebuilt/staged; Godot smokes pass with deterministic torch ember/smoke FX checks; `examples/weather-fades.json` and `examples/cinematics.json` re-rendered after stabilization/torch FX through native resolver to probed/decoded 360-frame 1280x720/30 fps H.264+AAC MP4s. Godot recording metrics on GTX 1060 Compatibility at 720p/30: weather-fades scenes ~1.45-1.56 ms CPU / 0.81-1.17 ms GPU per frame; cinematics scenes ~1.28-1.54 ms CPU / 1.00-1.44 ms GPU. `movie.json` hash remained `57235A0E...9A85`. See `docs/EXPERIMENTS.md`.
- P5 local speech/lip-sync slice evidence (2026-12-21): Python tests 19/19 pass across speech routing and audio pipeline suites (9 speech + 10 audio). Added `config/speech_languages.json` + `docs/LANGUAGE_REGISTRY.md` with Hmong `feasibility_review_required` gate; `--dialogue-mode` and `bubble` toggles; text-derived `visemes` (0..4) + amplitude mouth shapes preserving expression width; WAV peak normalization. `visual_smoke.gd` verifies viseme width/reset and invalid viseme rejection; bridge/headless smokes remain green.
- P5 audio normalization/AV mux slice evidence (2026-12-21): `scripts/mix-dialogue-audio.py` (deterministic 48k stereo scene mix for dialogue/music/sfx, peak normalization, safe `res://audio/` paths/bounds) and `scripts/normalize-audio.py` (two-pass FFmpeg loudnorm -16 LUFS/-1.5 dBTP, 48k stereo PCM) integrated into `render-story.ps1` (v3 cache key; Godot AVI audio dropped). Synthetic offline speech fixture rendered through native resolver: 360 frames 12.000 s H.264+AAC 48k stereo, decode 0; speech clip integrated -16.0 LUFS true peak -14.0 dBFS (silent scene clip -91 dB); `examples/audio-mix.json` rendered from checked-in generated assets: 179 frames 5.9667 s video, -16.1 LUFS integrated, -1.5 dBFS true peak, decode 0. 24/24 native CTest targets pass; Godot visual/character smokes exit 0; `movie.json` hash restored `57235A0E...9A85`.
- P6 capability/validation/repair slice local evidence (2026-12-21): 25/25 Release CTest targets pass (`planner_tests` added); `cineforge capabilities` emits `cineforge.capabilities.v1` (17 actions, 6 biomes, weather/grammar/limits) and `cineforge validate-script` returns structured `cineforge.script-validation.v1` reports with exit 0/1. Planner output now carries `cineforge.story.v1` (legacy schema-less stories accepted, wrong schema rejected, resolver preserves schema). Godot bridge exposes `capability_manifest()` and `character_smoke.gd` verifies it; extension rebuilt/staged and smokes pass. `generate-windows.ps1` builds remote instructions from discovered capabilities and performs at most one validation-driven repair request; fake loopback HTTP server test confirmed invalid response -> validator error -> repaired valid script -> story JSON (2 requests, exit 0). See docs/AUTOMATIC_DIRECTOR.md and EXPERIMENTS.md.
- P6 completion slice local evidence (2026-12-21): 25/25 Release CTest targets pass with extended `planner_tests` (markdown normalization, comma/`and`/`then` compound clauses, discourse markers, `takes`/`shakes her head`/`walks to the left` aliases, 3-scene/multi-objective long-form prompt with exact 900-frame budget, wrong-schema rejection). Capability manifest now advertises planners `local/chat-completions/action-file` and normalizer `cineforge.script-normalizer.v1`; extension rebuilt/staged and visual/character smokes pass. `generate-windows.ps1 -Director ActionFile -DirectorFile` validated a markdown-bulleted compound script to schema-tagged story JSON; fake localhost ChatCompletions repair test still passed (2 requests, exit 0). `movie.json` hash remained `57235A0E...9A85`. See `docs/AUTOMATIC_DIRECTOR.md` and `docs/EXPERIMENTS.md`.
- P7 render reliability slice local evidence (2026-12-21): `render-story.ps1` now runs isolated `build/jobs/<id>` jobs under `build/story/render.lock`, passes absolute `--movie` plus `--size`/Godot `--resolution` to `main.gd` (shared `movie.json` untouched), writes `cineforge.render-manifest.v1` with dependency/build/file hashes, clip metadata and validation, v4 cache keys with global silent-clip cache and `-Resume`; preview=640x360/veryfast/crf28, final=1280x720/medium/crf18; exact ffprobe/decode validation for every clip and final movie; per-phase timing, Godot CPU/GPU ms/frame and sampled engine peak working set; `render-windows.ps1` uses a captured process runner and supports isolated paths/logs/metrics; `package-release.ps1` produced a 3,024,375-byte 133-file release zip/manifest/checksum. Evidence: audio-mix final 179 frames/1280x720 decode0, render16.26s/encode3.80s, CPU1.62/GPU1.41 ms/frame, peak WS159.6MB (~152MiB), resume0.35s (resumed=true); preview640x360 179 frames CPU1.65/GPU1.00 ms/frame, peak155.5MB; weather-fades multi-scene preview 360 frames decode0; cache test silent150-frame preview 14.26s -> 0.35s cached; lock rejection preserves existing lock. `movie.json` hash stopped being mutated and remained `57235A0E...9A85`. See STORY_RENDERING.md/PERFORMANCE.md/EXPERIMENTS.md.
- P8 style providers local evidence (2026-12-21): `style_voxel.gd` (original default), `style_lowpoly.gd` (faceted low-segment meshes) and `style_cartoon.gd` (smooth spheres/capsules) share the semantic rig contract (limb pivots, hand sockets, head/face rig, sword/accessories, role/pose contract, authorized PNG/OBJ imports with provenance). `supported_visual_styles()` validates/preserves scene `visual_style`; capabilities manifest exposes `visual_styles`; `render-story.ps1 -VisualStyle` overrides styles and adds provider files to dependency hashes. 25/25 Release CTest pass; extension rebuilt/staged; headless character/visual smokes pass including cross-style identical compiled camera/animation serialization. `examples/style-showcase.json` 3-scene final render (voxel/lowpoly/cartoon) completed 540 frames 1280x720 decode OK, 18.000 s, 5,245,148 bytes, elapsed 39.06 s, CPU1.29-1.47/GPU1.02-1.14 ms per frame, peak WS143.7-145.6 MB; sampled frames reviewed. Preview `-VisualStyle cartoon` override on audio-mix passed 179 frames/640x360. `movie.json` hash remained `57235A0E...9A85`. See docs/STYLE_PROVIDERS.md and EXPERIMENTS.md.
- P9 creator workflow/benchmark local evidence (2026-12-21): 26/26 Release CTest pass (`studio_tests`), Python suites 24/24 (9 speech + 10 audio + 5 workflow), headless visual/character smokes pass; `package-release.ps1 -Version p9-test -SkipBuild` produced a 148-file 3,079,988-byte zip (SHA-256 `560fffcc...fc9d056f`) including studio/benchmark scripts, workflow tests, library and benchmarks; `story-info`/`story-edit` and `scripts/studio.ps1` validated (library list, new with style/world/character library, preview, edit, preview render 180 frames 640x360 decode OK). Full `benchmarks/challenge-20.json` preview sweep (manifest SHA-256 `42982755...05344ad`, 21 style variants): 20/20 planned, 21/21 rendered, 37,800 frames, wall 1033.53 s, render avg 48.42 s/p50 47.53 s per variant, CPU 1.07-1.88/GPU 0.60-1.28 ms per frame, peak WS142.9-288.4 MB, 0 failures, 0 decode/black issues. Contact-sheet review found coherent scenes/styles/continuity plus documented visual defects: bubble clipping at frame edge and close-up actor/prop occlusion. Details in docs/CREATOR_WORKFLOW.md and EXPERIMENTS.md.
- P9 quality-hardening follow-up local evidence (2026-12-21): bubble clamping uses Label3D AABB viewport projection with 16 px margin + `no_depth_test`/priority 10 (`visual_smoke` edge/long-text determinism check); actor-aware camera occlusion and 1.35 m clearance penalty plus per-frame subject ignore (`composition.hpp`/`extension.cpp`), and hard cuts for auto cross-subject focused cuts (`director.hpp`); 26/26 CTest pass (`composition_tests`/`director_tests` extended), smokes pass. Full 20-story/21-variant preview regression: 37,800 frames, wall 989.02 s, median render 47.6 s, 0 failures/decode/black; affected contact sheets (`c01/c04/c05/c07/c13/c14/c16/c17/c15/c20`) visually rechecked and earlier bubble clipping/close-up dominance are resolved in sampled frames.
- Environment detail enrichment local evidence (2026-12-21): added `environment_fx.gd` with bounded deterministic clouds, flowers, stream flow ripples, floating ducks, birds, butterflies and night fireflies across voxel/low-poly/cartoon styles; near-camera insect culling verified after review. `visual_smoke`/`character_smoke` pass; `examples/environment-showcase.json` 3-scene preview render 360 frames 640x360 decode OK (24.52 s, CPU 1.61-1.82/GPU 0.77-0.84 ms per frame, peak WS 138.9-150.1 MB) with sampled frames visually reviewed. See docs/ENVIRONMENT_DETAILS.md and EXPERIMENTS.md.
- Music/SFX preset wiring local evidence (2026-12-21): added `library/audio.json` (`adventure`/`ambient`/`silent`); `studio.ps1 new` defaults to adventure music + scene-start chime + movement step SFX, `edit -MusicPreset` can change/remove them and honors resolver validation. `examples/music-showcase.json` preview render 240 frames 640x360 decode OK (486,316 bytes, 19.26 s) with AAC 48k stereo audio measured -16.16 LUFS / -1.13 dBTP (non-silent); `tests/workflow_tests.py` validates audio library. Spoken dialogue voice is still not synthesized by this slice.
- Anime style slice local evidence (2026-12-21): added `style_anime.gd` + `anime_toon.gdshader` (cel-banded toon shader, dark inverted-hull outlines, large anime eyes, bangs/ahoge, rounded body, outlined cel stage/props); `anime` is now a validated `visual_style`/`-VisualStyle` and `studio.ps1 new` defaults to it when `-Style` omitted. `examples/anime-showcase.json` preview render 240 frames 640x360 decode OK, 543,375 bytes, 19.41 s, CPU 2.26/GPU 0.98 ms per frame, peak WS 158.4 MB, music/SFX audio; sampled frames reviewed. 26/26 CTest, 26 Python tests, visual/character smokes pass; `movie.json` hash unchanged.
- Still pending/not passed: P5 revisit (real Piper/OpenAI execution and provider/native-speaker validation, phoneme-exact lip-sync), local Windows SAPI speech integration/verification, and P7/P8/P9 refinements (direct VRAM query, cold-build benchmark statistics, skinned rig import/IK/LODs, style grammar, GUI, physics water/richer interior/interactive wildlife). Live external model endpoints remain optional/unverified. Do not report them as passed.

## 4. Local start (Windows PowerShell)
From the existing local clone, check for uncommitted user work; never discard it. If safe:
```powershell
git status --short --branch
git fetch origin
git switch feature/asset-factory
git pull --ff-only
git log -1 --oneline
```
For a new clone: `git clone -b feature/asset-factory https://github.com/lrng2fsh/CineForge.git`.

Prerequisites: VS 2022 C++ desktop workload, CMake, Git, Python 3 (Godot bindings), Godot 4.3 x64 console executable, FFmpeg and FFprobe in PATH. Resolve exact installed Godot filename rather than assuming the example path:
```powershell
Get-ChildItem C:\work\dev\tools -Recurse -Filter '*win64_console.exe'
Get-Command cmake, git, python, ffmpeg, ffprobe
Set-ExecutionPolicy -Scope Process Bypass
$godot = 'C:\work\dev\tools\Godot_v4.3-stable_win64_console.exe'
& $godot --version
```
The execution-policy change is process-local. If unavailable, use a permitted shell invocation; do not bypass organization rules.

### Native tests, build, headless and graphical demo
```powershell
cmake -S . -B build/core-release -G "Visual Studio 17 2022" -A x64
cmake --build build/core-release --config Release
ctest --test-dir build/core-release -C Release --output-on-failure
& .\scripts\build-windows.ps1 -Configuration Release -Jobs 2
& $godot --headless --path integrations/godot/demo --script res://visual_smoke.gd
& $godot --headless --path integrations/godot/demo --editor --import
& $godot --headless --path integrations/godot/demo --fixed-fps 30
& .\scripts\render-windows.ps1 -Godot $godot -Mp4
```
All 22 native test executables are registered in CMake/CTest (the matrix in `.github/workflows/ci.yml` runs the suite on Linux, macOS and Windows). Check `$LASTEXITCODE` after external commands and record nonzero codes. Story rendering resolves continuity through `build/director/Release/cineforge.exe resolve-story`; `render-story.ps1` ensures that standalone resolver is current before rendering.

Single-clip outputs: `build/cineforge-demo.avi` and `build/cineforge-demo.mp4`. Native DLL is `integrations/godot/demo/bin/cineforge.dll`. Release and Debug build trees are isolated in `build/godot-release` and `build/godot-debug`. Close Godot before replacing DLL. Initial dependency compilation can be slow; subsequent native builds should be incremental. No parallel render runs against the shared demo project.

### Planner-only and real movie run
```powershell
$prompt = @'
Scene in village named haven at dusk.
A zombie meets a hero.
The hero draws a sword.
The hero strikes the zombie.
Scene in forest at night.
Hero says "I have to find shelter!".
Scene in river at dawn with fog.
Hero waves.
Scene in mountain at day.
Hero walks right.
Scene in interior named lodge at night.
Hero waits.
Scene in village named haven at day.
Hero says "Home again!".
'@
& .\scripts\generate-windows.ps1 -Prompt $prompt -Duration 24 -PlanOnly
& .\scripts\generate-windows.ps1 -Prompt $prompt -Duration 24 -Godot $godot
```
Planner output: `build/director/story.json` and prompt file. Story render output: stable `build/story/movie.mp4`/`manifest.json` copies with per-job intermediate clips/metadata in `build/jobs/<id>/`. Use `-SkipNativeBuild` only after staging a current DLL. On a new engine commit or native edits, build it first. The CLI currently exposes `plan`, not a direct `generate` command; the PowerShell wrapper orchestrates rendering. To render a checked-in story directly: `& .\scripts\render-story.ps1 -Story examples/world-story.json -Godot $godot`.

### Render verification
```powershell
ffprobe -v error -show_streams -show_format -of json build/story/movie.mp4
ffmpeg -v error -i build/story/movie.mp4 -f null -
New-Item -ItemType Directory -Force build/review | Out-Null
ffmpeg -y -i build/story/movie.mp4 -vf "fps=1,scale=640:-1" build/review/frame-%04d.png
```
Verify output duration/frame count, resolution, streams and successful decoding; watch playback and inspect sampled frames. At 24 seconds and 30 fps the plan expects 720 frames; if encoded duration differs, inspect clip and concat timing before claiming success. Time build/plan/render/encode separately and record actual hardware/VRAM and renderer settings. Do not upload artifacts to public GitHub by default. If visual inspection isn't possible, say so.

## 5. Completed milestones and next assignment (P0-P9 complete; follow-ups)
1. P0 and P1 are complete with their validation evidence recorded in `docs/EXPERIMENTS.md`.
2. P2 is locally verified as a prototype: named procedural recipes, dynamic role contracts, authorized bounded PNG/restricted OBJ import with provenance/hash enforcement, and voice metadata handoff/provider voice resolution. The 21-target native CTest suite, Godot smokes, offline fake-provider tests and graphical import fixture pass. External provider execution, full audio mux and 2D-to-3D conversion remain explicitly unverified/out of scope.
3. P3/P4/P6/P7/P8/P9 are complete as locally verified prototypes; P5 local slices are delivered with external-provider items deferred per the revisit note. P9 includes native/CLI story preview/edit, creator libraries, `studio.ps1` preview/final render controls, the 20-story 60-second challenge suite, full preview benchmark report/contact sheets and documented visual-quality follow-ups. All planned roadmap priorities are now done as prototypes; dialogue bubble edge clamping and actor-aware close-up occlusion were fixed and regression-verified, and procedural environment details (clouds/flowers/stream ripples/ducks/birds/butterflies/fireflies) were added and visually reviewed (2026-12-21). Safe follow-up work: interactive wildlife/physics water, revisit P5 when external speech inputs are available, and add direct VRAM/cold-build statistics. Keep work small/tested and update docs/EXPERIMENTS.

## 6. Known engineering risks
- Godot-cpp 4.3 MSVC CRT configuration must remain consistent; do not switch generator/VS version casually.
- Story renders are isolated in `build/jobs/<id>` with per-job scene JSON/AVIs/logs/clips and an exclusive `build/story/render.lock`; shared `integrations/godot/demo/movie.json` is no longer mutated by story renders. Direct `render-windows.ps1` runs still use the shared project/default movie.json; avoid concurrent direct renders and preserve the protected movie.json hash (`57235A0E...9A85`).
- On Windows PowerShell 5.1, native stderr must not be turned into a terminating error while checking `$LASTEXITCODE` (see render-story.ps1 `Run`); concat can emit non-monotonic audio DTS warnings even when probe/decode pass. Scope `Continue` around native invocation and validate exit codes explicitly.
- Clip cache key v4 includes Git revision/dirty state, DLL/Godot/FFmpeg/runtime/scripts/assets hashes, preset/encode/audio settings and resolved scene JSON (including visual_style). Dirty worktrees are part of the key; still rebuild/stage a current DLL before claiming verification and clear only generated cache files if needed (never delete user output or another job's lock).
- Concat stream layouts and audio tracks may differ. Harden render/export validation before promising production reliability. Preserve separate audio/bubbles/none settings.
- The native scene compiler, text planner and PowerShell continuity have multiple sources of truth. Consolidate gradually after behavior has tests. Do not migrate everything at once.
- Current camera scores prop obstruction, not all meshes; default visual quality needs observation, especially tight indoor/combat shots.
- Existing docs from the initial scaffold may describe features as pending after they were implemented. Update affected docs as needed rather than obeying old status text. Source code plus this handoff and tests take precedence.
- The public repository has no confirmed root license in this snapshot. Do not assume third-party source/assets or external templates are licensed for redistribution. Obtain user choice before assigning a project-wide license; track dependency obligations.

## 7. Codex operating model
Use the existing architecture and branch; design/test/implement/compile/render/review/fix autonomously within actual permissions. Small commits, clear acceptance evidence, no destructive Git, no unapproved main merge or external charges. Prioritize a reusable engine over one impressive demo. Report concrete outcomes and limitations, update roadmap and continue to the next slice when safe. If genuine permission or input is required, ask once with a specific reason.


## 8. Copy-paste initial Codex prompt
```text
Take ownership of CineForge development in this local repository. Read AGENTS.md,
docs/HANDOFF.md, docs/ARCHITECTURE.md, docs/ROADMAP.md, docs/QUALITY_GATES.md,
and docs/ANIMATION_V3.md. Inspect the current branch, CI, Windows toolchain
and worktree. Start with P0: consolidate all native tests and verify actual
local Godot movie rendering. Fix real blockers, record evidence and commit
focused changes. Then implement Animation V3 in the specified slices and
continue through the prioritized roadmap as safely and autonomously as
possible. Preserve existing behavior, original assets and C++20 architecture.
Do not use generative video models, hardcode story-specific workflows, discard
my local changes, force-push, merge to main, or use paid external services
without authorization. Run tests and inspect real renders before declaring
milestones complete. Keep docs/EXPERIMENTS.md and the roadmap updated.
Only stop for a genuine blocker that requires my input.
```
