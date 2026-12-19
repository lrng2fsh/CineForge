# Godot adapter
Requires Godot 4.3, CMake, a C++20 compiler, Git, Python 3 and network for godot-cpp. Windows users: see [Windows build and render instructions](../../docs/WINDOWS.md). Multi-config generators support one configuration per build tree; set CMAKE_BUILD_TYPE to match --config. From repository root:
```sh
cmake -S integrations/godot -B build/godot -DCMAKE_BUILD_TYPE=Release
cmake --build build/godot --config Release
godot --headless --path integrations/godot/demo --editor --import
godot --path integrations/godot/demo --fixed-fps 30 --write-movie demo.avi
```
The native bridge exposes geometry and timeline samples; the thin demo script creates meshes and cameras. This is a short smoke test, not a general movie compiler. Movie output requires a working graphics backend. For MP4: ffmpeg -i integrations/godot/demo/demo.avi -c:v libx264 -pix_fmt yuv420p demo.mp4 (adjust input path if needed). Headless CI validates the adapter; graphical movie output still requires local verification.
