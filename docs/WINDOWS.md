# Windows local rendering

Prerequisites: Windows x64, Visual Studio 2022 (Desktop development with C++), CMake, Git, Python 3 (for godot-cpp binding generation), Godot 4.3 standard x64 (prefer the console executable), and a working GPU driver. FFmpeg is optional for MP4 and required for the story renderer. The first build downloads godot-cpp.

## Update an existing clone

In PowerShell, from the repository root:

```powershell
git fetch origin
git switch feature/asset-factory
git pull --ff-only
```

For a new clone instead:

```powershell
git clone -b feature/asset-factory https://github.com/lrng2fsh/CineForge.git
cd CineForge
```

## Build the native extension

Close any running Godot editor or demo first so Windows can replace the DLL.

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build-windows.ps1
```

The default Release build uses build/godot-release; Debug uses build/godot-debug (pass -Configuration Debug). Pass -Jobs 2 to reduce parallel compilation if system RAM or responsiveness is an issue. The old build/godot directory is not removed. The first build in a new directory takes time; later builds are incremental. The script stages the selected DLL in integrations/godot/demo/bin/cineforge.dll.

Godot-cpp 4.3 selects /MD or /MDd at configure time based on CMAKE_BUILD_TYPE. The adapter limits multi-config generators to that configuration (Release by default); configure a separate build tree for a different configuration. The native DLL and godot-cpp must use the same CRT and iterator debug level.

## Render without compiling

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\render-windows.ps1 -Godot "C:\work\dev\tools\Godot_v4.3-stable_win64_console.exe"
```

Adjust the executable path for your installation. This imports the project and starts the graphical movie recorder; it does not run CMake. Repeat it after changing demo/movie.json or GDScript. Re-run the build script after changing C++ code or updating the engine.

Add -Mp4 if FFmpeg is on PATH; add -Build if you prefer the previous one-command build-and-render behavior (Release). The AVI is written to build/cineforge-demo.avi (or -MovieOut), the optional MP4 to build/cineforge-demo.mp4. `-MoviePath`, `-Resolution`, `-UserArgs`, `-LogPath`, `-SkipImport` and `-MetricsPath` support isolated job runs from `render-story.ps1`; the default for direct runs remains `res://movie.json` at 1280x720/30fps. For story rendering use `scripts/render-story.ps1` (isolated job dirs, manifests, preview/final presets, `-VisualStyle voxel|lowpoly|cartoon|anime`, cache/resume and ffprobe validation; see [STORY_RENDERING.md](STORY_RENDERING.md) and [STYLE_PROVIDERS.md](STYLE_PROVIDERS.md)). Do not run multiple builds or renders against the same demo project concurrently; render jobs use their own lock.

The Godot adapter CI workflow builds and runs headless smoke tests for both MSVC Release and Debug, alongside the Linux smoke checks. These checks exercise DLL loading and timeline execution; they do not validate graphical AVI output or performance on a local GPU.

## Creator workflow and benchmarks

See [CREATOR_WORKFLOW.md](CREATOR_WORKFLOW.md) for `scripts/studio.ps1` (library listing, prompt-to-story creation, story preview/edit and preview/final render controls) and `scripts/benchmark-challenges.ps1` (20-story 60-second challenge suite). Quick examples:

```powershell
& .\scripts\studio.ps1 -Command library
& .\scripts\studio.ps1 -Command new -PromptFile script.txt -Duration 60 -Style lowpoly -WorldPreset glade -ApplyCharacterLibrary -Output build/story.json
& .\scripts\studio.ps1 -Command preview -Story build/story.json
& .\scripts\studio.ps1 -Command render -Story build/story.json -Preset preview -Godot $godot -SkipBuild
```
