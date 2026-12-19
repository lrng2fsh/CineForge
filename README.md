# CineForge
Autonomous procedural cinematic engine. C++20 core, optional LLM director, Godot adapter. No generative video models.

## Build
```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/cineforge
```
The initial CLI emits a deterministic procedural motion timeline, not a rendered movie.

## Windows Godot rendering

See [Windows setup](docs/WINDOWS.md) for separate native build and movie rendering commands, including optional MP4 export.

## Generate a custom story
The local text director compiles supported English action sentences into MovieIR story JSON, with optional chat-completions prompt translation. See [text-to-movie commands and limits](docs/TEXT_DIRECTOR.md).

## Voxel action movies
See [Combat V1](docs/COMBAT.md) for generating sword encounters, blocking, dodging, and zombie animation from supported text instructions.

## Multiple environments
See [World Factory V2](docs/WORLD_FACTORY.md) for named forest, village, mountain, river and interior stages, day/night presets, and multi-location stories.
