# Windows local rendering

Prerequisites: Windows x64, Visual Studio 2022 with Desktop development with C++, CMake, Git, Godot 4.3 standard x64 executable (prefer the console executable), and a working GPU driver. FFmpeg is optional for MP4. First build downloads godot-cpp.

In PowerShell:
```powershell
git clone -b feature/godot-integration https://github.com/lrng2fsh/CineForge.git
cd CineForge
powershell -ExecutionPolicy Bypass -File .\scripts\render-windows.ps1 -Godot "C:\Tools\Godot_v4.3-stable_win64_console.exe"
```
Replace the Godot path with your actual executable. If already cloned, use git fetch origin, git switch feature/godot-integration, and git pull --ff-only instead.

Add -Mp4 to the script invocation if FFmpeg is installed and on PATH. Output: build/cineforge-demo.avi (and optional MP4). The first demo is approximately two seconds at 30 FPS. The script builds the extension, imports the project, runs the graphical movie recorder and checks that output exists. It has not yet been tested on Windows. Report compiler errors, Godot logs, and the rendered video for validation.
