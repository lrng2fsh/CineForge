# Creator workflow and challenge benchmarks (P9)

CineForge remains CLI-first: the creator workflow edits validated story JSON and uses the existing isolated render pipeline (`scripts/render-story.ps1`) rather than a GUI. No cloud service or LLM is required.

## Libraries

Checked-in original presets live in `library/`:

- `library/characters.json` (`cineforge.library.characters.v1`): named procedural recipes (`brann`, `tessa`, `ada`, `sable`, `mira`, `zed`, `hero`) using the same role/color/proportion/accessory recipe schema as story appearances. No external assets.
- `library/worlds.json` (`cineforge.library.worlds.v1`): named world presets (`glade`, `rainwood`, `haven`, `riverbend`, `summit`, `dunes`, `hearth`, `dawnfield`) with biome/time/weather/fog/seed.
- `library/styles.json` (`cineforge.library.styles.v1`): `voxel` (default), `lowpoly`, `cartoon` provider ids, labels, descriptions and provider script paths.
- `library/audio.json` (`cineforge.library.audio.v1`): original generated music/SFX presets. `adventure` (looping `loop.wav`, scene-start `chime.wav`, movement `step.wav` every 18 ticks), `ambient` (music only) and `silent` (remove preset music/SFX). `studio.ps1 -Command new` applies `adventure` by default; pass `-MusicPreset ambient|silent` or use `-Command edit -MusicPreset ...` to change it. Music/SFX are validated and mixed by `render-story.ps1` into loudness-normalized 48 kHz stereo AAC.

List them with:

```powershell
& .\scripts\studio.ps1 -Command library
& .\scripts\studio.ps1 -Command library -LibraryType worlds -Output build\worlds.json
```

## Creator commands

```powershell
# Create a validated story from a prompt/action file; optional style/world/character-library/audio edits.
# New stories default to original blocky voxel style and adventure music/start chime/step SFX.
& .\scripts\studio.ps1 -Command new -PromptFile script.txt -Duration 60 -Style voxel -WorldPreset glade -MusicPreset adventure -ApplyCharacterLibrary -Output build\my-story.json

# Preview a compact validated summary plus story-info JSON.
& .\scripts\studio.ps1 -Command preview -Story build\my-story.json -Output build\my-info.json

# Edit supported fields with native validation; story JSON stays editable.
& .\scripts\studio.ps1 -Command edit -Story build\my-story.json -Output build\edited.json -Style cartoon -DialogueMode bubbles -WorldPreset rainwood -Scene scene-1

# Render with preview/final controls through the isolated job pipeline.
& .\scripts\studio.ps1 -Command render -Story build\edited.json -Preset preview -Godot $godot -JobDir build\jobs\my-preview -SkipBuild
& .\scripts\studio.ps1 -Command render -Story build\edited.json -Preset final -Godot $godot -JobDir build\jobs\my-final -SkipBuild -Output build\my-movie.mp4
```

The native CLI backing preview/edit is also directly usable:

```powershell
& .\build\director\Release\cineforge.exe story-info --input story.json --output info.json
& .\build\director\Release\cineforge.exe story-edit --input story.json --output edited.json --style cartoon --dialogue-mode bubbles --scene scene-1 --time night --weather rain
```

### Multi-chapter movies

`scripts/render-chapters.ps1 -Stories story1.json,story2.json,... -Godot <godot> -Preset preview|final -OutputDir build/chapters/<run>` renders each chapter through `render-story.ps1` into isolated chapter jobs, concatenates their validated MP4s, verifies the combined frame count/decode, and writes `chapters-manifest.json` (`cineforge.chapter-render.v1`) with per-chapter hashes/frames and final movie metrics. `-Output` selects the final MP4 path, `-Resume` reuses chapter jobs, and `-SkipBuild` skips Godot rebuilds. `-CarryState` runs `scripts/apply-chapter-state.py` between chapters, carrying actor equipment/downed flags (and same-location positions), dragon positions, and object ownership/positions from the previous resolved chapter into the next story before rendering. Verified with spoken-dialogue + music chapters: 2 chapters, 540 frames, 18.04 s, decode OK, 872,246 bytes. When a carried actor is downed, the carryover script prepends a recovery action, shifts existing chapter timings by the recovery window and extends scene ticks so planner-authored next chapters can resume normally; resolver validation passes.

`story-info` emits `cineforge.story-info.v1`: scene count, exact frame budget/duration, cast/roles, visual styles, action/dialogue/object/shot/fade/sfx/music counts and per-scene summaries. `story-edit` validates style (`voxel|lowpoly|cartoon`), dialogue mode (`both|audio|bubbles|none`), time (`day|dawn|dusk|night`), weather (`clear|rain|snow`) and scene selection, applies edits, and revalidates through the native resolver; unknown values/scenes reject without writing output. World-preset and character-library application in `studio.ps1` also runs resolver validation before accepting the file. `studio.ps1 -Command render` wraps `render-story.ps1` (preview 640x360/veryfast/CRF28 or final 1280x720/medium/CRF18, isolated job/lock, dependency hashes, cache/resume, ffprobe/decode validation, manifest).

## 20-story 60-second challenge suite

`benchmarks/challenge-20.json` (`cineforge.challenge.v1`) contains 20 original independent prompts, all 60 seconds / 1800 frames at 30 fps, mapped to the categories in [QUALITY_GATES.md](QUALITY_GATES.md): delivery dialogue, forest zombie, village defense, conflicting objectives, river meeting, mountain travel, interior conversation, dawn-to-night progression, return to a named location, chase, jump/recovery, drop/retrieve prop, apology, misunderstanding, eight-actor crowd, zombie motion, quiet non-dialogue, multilingual bubbles, continuity mystery and a two-style case (`voxel` + `cartoon`, 21 style variants total). Each case declares expected scene/actor/dialogue/object counts and exact frame budget; there is no per-story engine code.

Run the reproducible benchmark:

```powershell
# Fast deterministic planning/resolution/info checks.
& .\scripts\benchmark-challenges.ps1 -PlanOnly -OutputDir build\benchmarks\plan

# Full preview render of all 20 cases / 21 style variants (sequential isolated jobs).
& .\scripts\benchmark-challenges.ps1 -Preset preview -Godot $godot -SkipBuild -OutputDir build\benchmarks\preview
```

The runner builds the planner (unless `-SkipNativeBuild`), plans each prompt, applies the declared style via `story-edit`, resolves, checks `story-info` against expectations, then renders each variant with `render-story.ps1 -SkipBuild` into `<OutputDir>/<case>/job`, validates the manifest/final movie, runs a bounded `blackdetect` scan, writes a 6-frame contact sheet (`samples/contact-sheet.png`) and emits `benchmark-report.json` (`cineforge.benchmark.v1`) plus `benchmark-report.md`. Reports record manifest SHA-256, git revision/dirty state, machine/CPU/GPU, per-case plan/resolve/info times, render wall time, clip/render/encode timing, CPU/GPU ms per frame, sampled peak working set, bytes/hash/frame count/decode result, check failures and black-segment counts. `-Resume` reuses an existing output directory and passes `-Resume` to near-identical jobs. The benchmark deliberately uses preview for the full 20-story sweep; final 720p spot checks remain separate evidence.

### Local benchmark evidence (2026-12-21)

- Manifest `benchmarks/challenge-20.json` SHA-256 `42982755e6531c3887a7f1a53497c4c164f1e84e177c7d234b83b6a5f05344ad`; host GTX 1060 / i7-6700HQ; Godot 4.3 Compatibility; preview 640x360; git `f0ceb52` plus uncommitted P9 changes (`dirty:true`).
- Plan-only sweep: 20/20 cases and 21/21 variants planned/validated, 2.87 s wall, plan avg 0.023 s.
- Full preview sweep (`build/benchmarks/challenge-preview/`): 20/20 planned, 21/21 rendered, 37,800 frames, wall 1033.53 s, per-variant render wall avg 48.42 s / p50 47.53 s / max 53.34 s, CPU 1.07-1.88 ms/frame, GPU 0.60-1.28 ms/frame, sampled peak working set 142.9-288.4 MB (8-actor crowd highest), 0 failed cases/variants, 0 decode/resolution/frame-count failures, 0 black segments. Multi-scene c08/c09/c19, 8-actor c15, multilingual c18, and voxel+cartoon c20 variants all passed.
- Visual review of the 21 contact sheets (6 frames each) found coherent scenes, continuity/time/style differences and readable action/expression motion. The follow-up quality-hardening slice fixed the initially observed dialogue-bubble edge clipping (Label3D AABB viewport clamp + no-depth-test/priority rendering) and close-up actor dominance (actor-aware camera occlusion/clearance + hard cuts across different-subject focused auto shots); the 21-variant preview regression passed again (37,800 frames, 0 failures/0 black) and affected contact sheets were rechecked.

### Interpretation and limits

- Deterministic and render checks measure validity, timing, resource use and obvious defects; visual coherence still requires review of contact sheets/full playback. Contact sheets sample six frames per variant, not every frame.
- `c18-multilingual` uses text dialogue bubbles in Spanish/French through the existing dialogue renderer; real external speech providers and phoneme-exact lip-sync remain the deferred P5 revisit items and are not claimed.
- Working-set memory is sampled system RAM, not dedicated VRAM; no NVML/nvidia-smi peak VRAM query is integrated.
- The workflow has no GUI yet; `studio.ps1` is Windows PowerShell and the native CLI also builds on Unix.
