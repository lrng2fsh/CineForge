# Godot adapter
Requires Godot 4.3 and CMake, C++20 compiler, Git and network for godot-cpp. From repository root:
```sh
cmake -S integrations/godot -B build/godot -DCMAKE_BUILD_TYPE=Release
cmake --build build/godot --config Release
godot --headless --path integrations/godot/demo --editor --import
godot --path integrations/godot/demo --fixed-fps 30 --write-movie demo.avi
```
The native bridge exposes geometry and timeline samples; the thin demo script creates meshes and cameras. This is a two-second smoke test, not a general movie compiler. Movie output requires a working graphics backend. For MP4: ffmpeg -i integrations/godot/demo/demo.avi -c:v libx264 -pix_fmt yuv420p demo.mp4 (adjust input path if needed). Build and render verification pending.
