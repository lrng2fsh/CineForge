# Render performance and reliability

P7 render jobs are isolated and dependency-recorded. Each `render-story.ps1` job writes `build/jobs/<id>/manifest.json` (`cineforge.render-manifest.v1`) with preset/settings, Git revision/dirty state, SHA-256 hashes of the extension DLL, Godot executable, FFmpeg version, runtime GDScript/scripts/authorized assets, story input/resolved hashes, clip cache keys, per-clip validation, concat time, final validation, machine/CPU/GPU metadata, and timings. See [STORY_RENDERING.md](STORY_RENDERING.md).

## Local measurements (2026-12-21, Windows/MSVC, GTX 1060, Godot 4.3 Compatibility, 30 fps)

- `examples/audio-mix.json`, final preset (1280x720): 179 frames / 5.9667 s video + AAC 48 kHz stereo, decode OK; one clip render 16.26 s, encode 3.80 s; Godot CPU 1.62 ms/frame, GPU 1.41 ms/frame; sampled engine peak working set 159,600,640 bytes (~152 MiB); final file 1,034,271 bytes. `-Resume` reused the clip in 0.35 s total (resumed=true, concat + validation only).
- `examples/audio-mix.json`, preview preset (640x360): 179 frames, decode OK; Godot CPU 1.65 ms/frame, GPU 1.00 ms/frame; engine peak working set 155,529,216 bytes (~148 MiB); 17.25 s first run.
- `examples/weather-fades.json`, preview multi-scene (640x360): 2 clips 179+181 frames = 360 frames / 12.000 s video + AAC, final validation decode OK; CPU 1.53-1.63 ms/frame, GPU 0.67-0.90 ms/frame; concat 0.06 s.
- Cache test (silent one-scene 150-frame preview): first job 14.26 s; new job with same key took 0.35 s with `cached=true`, final frame count 150 and decode OK.
- Lock test: an existing `build/story/render.lock` rejects a new job and is preserved.
- `examples/style-showcase.json`, final multi-style (voxel/lowpoly/cartoon), 1280x720, 3 clips 178+181+181 = 540 frames / 18.000 s decode OK, 5,245,148 bytes; clip render 16.26/7.41/7.66 s, encode 2.18/1.72/2.26 s, Godot CPU 1.29/1.35/1.47 ms/frame, GPU 1.14/1.02/1.08 ms/frame, sampled peak working set 145.6/143.7/145.2 MB, job elapsed 39.06 s, concat 0.10 s.
- P9 challenge-20 full preview benchmark (640x360, 21 style variants, 1800 frames each = 37,800 frames, GTX 1060 / i7-6700HQ, isolated jobs, 2026-12-21): wall 1033.53 s; plan avg 0.022 s (max 0.038 s); per-variant render wall avg 48.42 s / p50 47.53 s / max 53.34 s; Godot CPU 1.07-1.88 ms/frame, GPU 0.60-1.28 ms/frame; sampled peak working set 142.9-288.4 MB (8-actor crowd highest); 0 decode/black failures; outputs 367,186-988,466 bytes. See [CREATOR_WORKFLOW.md](CREATOR_WORKFLOW.md) and `docs/EXPERIMENTS.md`.
- P9 quality-hardening regression preview run (20 stories / 21 style variants, 37,800 frames, 2026-12-21): wall 989.02 s, median per-variant render 47.6 s (one 3.18 s validated cache hit for `c13`), 0 failures/0 decode/0 black; added actor-occluder scoring has negligible frame-time impact.
- Environment showcase preview (`examples/environment-showcase.json`, 3 clips/360 frames 640x360 voxel/lowpoly/cartoon, 2026-12-21): elapsed 24.52 s; clip CPU 1.61/1.72/1.82 ms/frame, GPU 0.84/0.77/0.82 ms/frame, peak WS 150.1/138.9/141.6 MB, decode OK. Ambient detail adds bounded shadowless meshes (<=141 meshes in sampled scene) with small frame-time increase and no navigation/collision changes.
- Music showcase preview (`examples/music-showcase.json`, 240 frames 640x360 low-poly with loop music/chime/steps, 2026-12-21): 19.26 s wall, 486,316 bytes, decode OK; mixed/normalized to -16.82 LUFS in-pipeline and measured -16.16 LUFS / -1.13 dBTP in final AAC output.
- Anime showcase preview (`examples/anime-showcase.json`, 240 frames 640x360 cel-shaded anime + music/SFX, 2026-12-21): 19.41 s wall, 543,375 bytes, decode OK; CPU 2.26 ms/frame, GPU 0.98 ms/frame, peak WS 158.4 MB.
- Earlier P4 measurements on the same workstation: weather-fades 1.45-1.56 ms CPU / 0.81-1.17 ms GPU per frame; cinematics 1.28-1.54 ms CPU / 1.00-1.44 ms GPU per frame.

## Interpretation and limits

The manifest's GPU timing comes from Godot Movie Maker per-frame logs; CPU time is Godot's reported CPU frame time. `render-windows.ps1` samples the Godot console process and its engine child process for peak working set (system RAM), not dedicated VRAM. Windows reports the GTX 1060 adapter RAM as 4,293,918,720 bytes (4 GB) while the workstation handoff describes 6 GB VRAM; no direct VRAM allocation query (NVML/nvidia-smi) is integrated, so peak VRAM is not claimed. Cold clean builds, long-duration memory behavior and multi-run statistical benchmarking remain refinement work for later performance passes; these numbers are local prototype measurements, not guarantees.

## Release packaging

`scripts/package-release.ps1 -Version <id>` stages selected docs/scripts/examples/config/source, the Godot demo project with staged extension DLL, and `bin/cineforge.exe`, writes `README-RELEASE.md` and `release-manifest.json` (file SHA-256/sizes, artifact hashes, git revision/dirty state), creates `build/release/CineForge-<id>.zip`, and writes a `.sha256` checksum and sidecar manifest. The package is a local prototype artifact; public repository root licensing remains unconfirmed and third-party redistribution is not authorized by this script.
