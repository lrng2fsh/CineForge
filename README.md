# CineForge

Autonomous procedural cinematic engine. Compile stories into editable animated movies without generative video models.

Native C++20 core; Godot rendering adapter planned; optional LLM director. Original voxel style first, then low-poly and organic cartoons.

## Build

`cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`

Initial milestone: deterministic procedural scene and motion timeline, followed by Godot rendering and video export.
