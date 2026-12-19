# CineForge — Codex development handoff

**Snapshot date:** 2026-12-19  
**Repository:** https://github.com/lrng2fsh/CineForge  
**Development branch:** `feature/asset-factory`  
**Last engine change at handoff:** `d11e0e8bd9ff07af62d5b17b7722a10e56bfb3eb` (World Factory V2). A later handoff commit may contain documentation only. Verify current HEAD before working.  
**First task:** P0 baseline verification below, then Animation V3.  
**Suggested Codex setting:** GPT-6.2 Sol / Medium; use narrower/lower-cost models for well-bounded tasks, escalate for difficult native/renderer issues. The user wants autonomous development, not repeated permission requests or manual pulls/renders for each safe iteration.

## 1. Product intent
Create an autonomous local cinematic studio that turns text into original procedural animated films. Start with voxel adventures (not a recreation of a particular game's assets); transition to low-poly and eventually 3D cartoons. The user should be able to describe a story, specify characters (eventually reference images and user-owned assets), duration, language and style, and receive an editable story/scene plus MP4. No generative video model. An LLM is optional for planning/translation, not required for deterministic animation or rendering.

The user's Windows machine has approximately 6 GB VRAM and Godot under `C:\work\dev\tools`. They have previously cloned the repository and rendered the original 4-second 720p/30-fps demo successfully. The improved forest demo was visually reviewed; newer combat and multi-location clips have not yet been graphically verified. Preserve that working baseline.

## 2. Implemented versus incomplete
| Area | Present | Limits / next work |
|---|---|---|
| C++20 core | Fixed-tick MovieIR, capability registry, validation, pose and motion compiler | Small action vocabulary, navigation and movement constraints; no generic physical simulation |
| Windows integration | Separate MSVC Debug/Release native builds, Godot 4.3 adapter, render-only path, AVI and optional FFmpeg MP4 | Need verify latest graphical Windows output, stale DLL/cache prevention, resumability and measured performance |
| Text director | Restricted English grammar and optional Chat Completions-compatible translator | Max 5 actors, 128 clauses, 2–300 sec, sequential beats and centralized movement; no unrestricted story generation; live external endpoint not verified |
| Characters | Original procedural block body, colors/build/hair, basic face, wave, walk, facing and zombie shamble | No expressive full rig, IK, run/jump/fall, death/recovery, gaze, meaningful facial motion or image-to-character workflow |
| Combat | Draw original sword, strike, authored block/dodge exchanges, recoil, wide shot, equipment continuity | Non-graphic authored outcomes, not collision/health simulation; dodge is a visual offset; no weapon alternatives or synchronized audio |
| Worlds | Forest/village/mountain/river/interior, named stable seed, day/dawn/dusk/night, outdoor fog, static torch/water | No continuous solar/weather simulation, physics water, particles, full terrain traversal/interior enclosure or dynamic revisit state |
| Objects | Pickup/drop/exchange and attachment prototypes | Object interactions and continuity not fully integrated into natural-language planning; validate through native and rendered tests |
| Camera | Establishing/dialogue/reaction/wide shots, explicit shots, prop-based obstruction scoring | Need shot repair, robust framing/occlusion, composition-aware transitions, action coverage and mesh-aware validation |
| Story | Ordered scene JSON, same-location positions, explicit yaw/equipment/appearances, named reproducible worlds | PowerShell continuity duplicates separate native compiler; scene changes respawn actors; full narrative state and arbitrary cast not supported |
| Dialogue and speech | Bubbles, optional audio, amplitude-driven mouth, translation fields, Piper/OpenAI preprocessing script | Speech provider and end-to-end mux not verified, no robust phoneme lip-sync or automatic multilingual translation; Hmong should be validated, not assumed |
| Output | Multi-scene render script, per-clip MP4, concat and silent-cache prototype | No automatic duration/stream integrity checks, dependency-complete cache key, worker isolation, checkpoints or guaranteed audio stream normalization |
| Art direction | Existing original voxel aesthetic | No implemented low-poly/cartoon provider; refactor shared semantic rig first; only ingest owned/licensed assets |

## 3. Evidence at snapshot
- Base user-tested Windows demo: 4.03s, 1280×720, 30 fps (the user's uploaded MP4). Not a proof that later features render correctly.
- World Factory V2: all 16 native test executables passed locally (GCC C++20); Godot 4.8 headless visual test and main script parse passed. The generated six-scene fixture has exactly 720 planned frames / 24 seconds.
- [C++ CI](https://github.com/lrng2fsh/CineForge/actions/runs/50554485766) completed successfully on Windows-2022, Linux and macOS, including Windows plan-only smokes. [Procedural world CI](https://github.com/lrng2fsh/CineForge/actions/runs/50554485786) passed. [Godot adapter CI](https://github.com/lrng2fsh/CineForge/actions/runs/50554485768): Linux Godot 4.3 full headless world/combat/navigation smoke passed; Windows Debug also passed, including world/combat/navigation smoke; Windows Release was still running when last checked. Recheck it before treating both Windows configurations as green.
- Graphical MP4 export on the latest commit, frame/audio validation, external LLM/speech provider behavior and VRAM/performance benchmarks are still pending. Do not report them as passed.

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
Current CTest only registers 4 executables (core, text director, combat, stage); the remaining 12 run in the separate world CI. **Do not confuse 4 CTest passes with all 16.** P0 must register the remaining tests in CMake, then validate on Windows and preserve/add Linux/macOS coverage. For now inspect `.github/workflows/world.yml` for the full standalone suite. Check `$LASTEXITCODE` after external commands and record nonzero codes.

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
Planner output: `build/director/story.json` and prompt file. Movie output: `build/story/movie.mp4` with numbered intermediate MP4s. Use `-SkipNativeBuild` only after staging a current DLL. On a new engine commit or native edits, build it first. The CLI currently exposes `plan`, not a direct `generate` command; the PowerShell wrapper orchestrates rendering. To render a checked-in story directly: `& .\scripts\render-story.ps1 -Story examples/world-story.json -Godot $godot`.

### Render verification
```powershell
ffprobe -v error -show_streams -show_format -of json build/story/movie.mp4
ffmpeg -v error -i build/story/movie.mp4 -f null -
New-Item -ItemType Directory -Force build/review | Out-Null
ffmpeg -y -i build/story/movie.mp4 -vf "fps=1,scale=640:-1" build/review/frame-%04d.png
```
Verify output duration/frame count, resolution, streams and successful decoding; watch playback and inspect sampled frames. At 24 seconds and 30 fps the plan expects 720 frames; if encoded duration differs, inspect clip and concat timing before claiming success. Time build/plan/render/encode separately and record actual hardware/VRAM and renderer settings. Do not upload artifacts to public GitHub by default. If visual inspection isn't possible, say so.

## 5. First Codex assignment (P0)
1. Verify branch, prerequisites and workspace cleanliness. Check current CI and read the local code. Preserve the existing demo and user work.
2. Register all 16 existing native test executables in CMake/CTest; retain each existing test and prove the full suite is invoked in Release (avoid assertions being compiled out). Align CI to a single full-suite test entry without reducing coverage. Add a command or documented invocation that stops on failed tests.
3. On Windows, rebuild the native extension, run headless smoke for the default and navigation/combat/world fixtures, and render the original demo plus the six-scene world story to uniquely named outputs under ignored build directories. Validate streams/frames/duration, review sampled output, and fix real blockers without adding new features yet.
4. Specifically check combat poses/weapon visibility, dialogue bubbles, correct named locations/daylight, camera framing, and restoration of demo/movie.json. A file existing is not sufficient evidence of success. For performance record a baseline on the user's 6 GB machine; do not invent a target result.
5. Record failures and evidence in docs/EXPERIMENTS.md; commit the P0 test/verification changes separately. Leave the branch clean except user files. If Windows/graphics cannot be accessed, complete the test infrastructure and mark the remaining proof blocked.
6. Proceed to [Animation V3](ANIMATION_V3.md), in its ordered slices, when baseline gates pass. Use [QUALITY_GATES.md](QUALITY_GATES.md), then [ROADMAP.md](ROADMAP.md). No hardcoded demo-only workflow.

## 6. Known engineering risks
- Godot-cpp 4.3 MSVC CRT configuration must remain consistent; do not switch generator/VS version casually.
- Script uses a shared demo/movie.json, mutable paths and fixed output names; `finally` restores it on normal exceptions, not necessarily forced termination. Save and compare its hash when rendering. Avoid concurrent jobs.
- Silent clip cache key currently includes clean Git revision + Godot command + scene JSON, not DLL/binary hashes, external dependencies or render settings. A stale DLL can produce misleading results; use current build and bypass/clear only the generated cache when necessary (do not delete user output).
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
