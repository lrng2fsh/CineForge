# CineForge
Autonomous procedural cinematic engine. C++20 core, optional LLM director, planned Godot adapter. No generative video models.

## Build
```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/cineforge
```
The initial CLI emits a deterministic procedural motion timeline, not a rendered movie.
