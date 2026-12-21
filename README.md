# CineForge
Autonomous procedural cinematic engine. C++20 core, optional LLM director, Godot adapter. No generative video models.

## Continue development

**Codex / developer: start with [Development handoff](docs/HANDOFF.md) and [AGENTS.md](AGENTS.md).** The first local task is baseline verification, followed by [Animation V3](docs/ANIMATION_V3.md). See the [roadmap](docs/ROADMAP.md), [architecture](docs/ARCHITECTURE.md), [product specification](docs/SPECIFICATION.md) and [quality gates](docs/QUALITY_GATES.md).

## Build native core
```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build -C Release --output-on-failure
```
The CLI can emit a simple motion demo (no arguments) or compile a constrained English script with `plan --prompt-file prompt.txt --duration 12 --output story.json`. The Windows wrapper builds the planner and orchestrates movie generation; the CLI does not directly render movies. All native test executables (including Animation V3) are registered in CTest.

## Windows Godot rendering
See [Windows setup](docs/WINDOWS.md) for separate native build and movie rendering commands, including optional MP4 export.

## Generate a custom story
The local text director compiles supported English action sentences into MovieIR story JSON, with optional chat-completions prompt translation. See [text-to-movie commands and limits](docs/TEXT_DIRECTOR.md).

## Voxel action movies
See [Combat V1](docs/COMBAT.md) for sword encounters, blocking, dodging, and zombie animation from supported text instructions.

## Multiple environments
See [World Factory V2](docs/WORLD_FACTORY.md) for named forest, village, mountain, river and interior stages, day/night presets, and multi-location stories.

## Visual styles
Original procedural voxel remains the engine/demo default. See [Style providers](docs/STYLE_PROVIDERS.md) for the low-poly, 3D-cartoon and cel-shaded **anime** providers, shared semantic rig/import contract, `visual_style` JSON field and `render-story.ps1 -VisualStyle` override. `studio.ps1 new` defaults to the cel-shaded anime style.

## Creator workflow and benchmarks
See [Creator workflow](docs/CREATOR_WORKFLOW.md) for `scripts/studio.ps1` (libraries, new/preview/edit/render), the native `story-info`/`story-edit` commands, and the 20-story 60-second challenge benchmark runner (`benchmarks/challenge-20.json`).

## Environment details
[Environment details](docs/ENVIRONMENT_DETAILS.md) documents the original procedural clouds, flowers, stream ripples/ducks, birds, butterflies and night fireflies added across voxel, low-poly and cartoon styles.

## Music and SFX
`studio.ps1 -Command new` applies the original `adventure` music/SFX preset by default (`library/audio.json`); change it with `-MusicPreset ambient|silent` or edit it with `-Command edit -MusicPreset ...`. Spoken dialogue voice remains opt-in/separate (local SAPI/Piper/OpenAI integration not yet verified).

