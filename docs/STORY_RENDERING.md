# Multi-scene rendering

Run `powershell -ExecutionPolicy Bypass -File scripts/render-story.ps1 -Story path/to/story.json -Godot path/to/godot_console.exe [-Preset preview|final] [-VisualStyle voxel|lowpoly|cartoon] [-JobDir path] [-Resume] [-SkipBuild] [-Resolver path]`. `-VisualStyle` overrides per-scene `visual_style` after resolution; see [STYLE_PROVIDERS.md](STYLE_PROVIDERS.md).

The script acquires an exclusive render lock (`build/story/render.lock`), resolves continuity with the standalone native `cineforge` resolver (`build/director` is rebuilt when its sources are newer), and renders inside an isolated job directory (`build/jobs/<timestamp>-<id>/` by default). It does **not** modify `integrations/godot/demo/movie.json`: each scene is written as `scene-NNNN-movie.json` in the job directory and passed to Godot via `--movie=<absolute path>`. Intermediate AVI, audio mix/normalized WAVs, per-clip MP4s, logs and clip metadata stay in the job directory. A stable copy of the final movie and manifest is written to `build/story/movie.mp4` and `build/story/manifest.json`; the script prints the stable movie path and job/manifest paths.

`-Preset preview` renders 640x360 at 30 fps with x264 `veryfast`/CRF 28; `-Preset final` renders 1280x720 at 30 fps with x264 `medium`/CRF 18. Both use 48 kHz stereo AAC 128 kbps and explicit dialogue/music/SFX mixing with two-pass loudness normalization (-16 LUFS, -1.5 dBTP). `-SkipBuild` skips rebuilding the Godot extension but still ensures the resolver is current.

## Manifest, cache and resume

Every job writes `cineforge.render-manifest.v1` containing preset/settings, git revision/dirty state, SHA-256 of the extension DLL, Godot executable, FFmpeg/version, runtime GDScript/scripts/assets, story input and resolved hashes, per-clip cache keys/metadata/validation, concat timing, final validation, machine/CPU/GPU metadata, and timings. Each clip also has `clips/scene-NNNN.json` metadata.

- Cache keys include preset/resolution/encode/audio settings, DLL/runtime/script/asset hashes, Godot hash, FFmpeg version, git revision/dirty state and the resolved scene JSON. Silent clips are cached under `build/cache/clips/<key>.mp4`; cached clips are revalidated with ffprobe/ffmpeg before use.
- `-Resume -JobDir <existing job>` skips clips whose recorded key and SHA-256 still match, and re-renders changed/missing clips. Using an existing non-empty JobDir without `-Resume` rejects. Concurrent jobs are rejected by the lock while active; a failed job only removes the lock it acquired.

## Validation

Every clip and the final movie are validated with ffprobe: H.264 video, preset width/height, `30/1` fps, exact expected frame count (`ticks+1` per clip; sum for final), AAC 48 kHz stereo audio, container duration tolerance, and a full `ffmpeg -f null -` decode. Validation results and hashes are stored in the manifest; mismatches fail the job. Concatenation can still emit known non-monotonic audio DTS warnings even when validation passes.

See [PERFORMANCE.md](PERFORMANCE.md) for measured job metrics and [EXPERIMENTS.md](EXPERIMENTS.md) for recorded evidence.
