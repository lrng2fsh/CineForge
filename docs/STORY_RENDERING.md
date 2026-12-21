# Multi-scene rendering

Run `powershell -ExecutionPolicy Bypass -File scripts/render-story.ps1 -Story path/to/story.json -Godot path/to/godot_console.exe`. Requires Windows build prerequisites, CMake, and FFmpeg. The script ensures the standalone native `cineforge` resolver in `build/director` is current, runs `cineforge resolve-story` to produce `build/story/resolved-story.json`, renders each resolved scene sequentially to numbered MP4 clips, and concatenates them into `build/story/movie.mp4`. It temporarily replaces `integrations/godot/demo/movie.json` and restores it in `finally`; do not run concurrent renders against the shared project.

`-SkipBuild` skips rebuilding the Godot extension but still verifies/rebuilds the small standalone resolver when its sources or CMake configuration are newer. `-Resolver path` can select a prebuilt resolver executable. Scene continuity rules are owned by the native resolver; see [STORY.md](STORY.md).

Silent scenes on clean Git checkouts reuse nonempty MP4s keyed by the resolved scene JSON, Git revision and Godot command; speech scenes bypass cache. Godot binary version, DLL hash and external dependencies are not fingerprinted yet. Missing audio streams are normalized at clip encode by the script's AAC arguments, but concat timing can emit harmless non-monotonic DTS warnings; verify final streams with ffprobe/ffmpeg. The runner does not yet automatically hard-fail on duration/stream mismatches.

Verified on `examples/world-story.json` (720 frames), the P3 `examples/continuity.json` object/revisit fixture and `examples/entry-exit.json` cast-presence fixture (each 360 frames, 12.000 s video, 12.021 s container, H.264 1280x720/30 fps + AAC, decode exit 0; see [EXPERIMENTS.md](EXPERIMENTS.md)).
