# CineForge product specification

## Goal
Given a text story, original or authorized character images/assets, style, duration and language, produce an editable cinematic project and a coherent, reproducible MP4 movie. Default to local procedural rendering with original voxel art; evolve to low-poly and expressive 3D cartoons using the same narrative and timeline core. No generative video models. Optional text planning and speech providers must be interchangeable and explicitly selected.

## Core requirements
- Configurable story structure: authored and assisted prompts, versioned semantic scene/actor/action/object definitions, reusable asset recipes and stable IDs, layered action channels, validated capability planning and deterministic timeline sampling.
- Characters: independent appearance, rig and voice identity; locomotion, interactions, gestures, emotion, gaze, facial expression, combat and prop attachment; original procedural assets and safe import of user-authorized assets.
- Worlds: seeded named settings, terrain, props, interiors, lighting/weather, navigation and continuity. Distinguish a cinematic cut/location spawn from simulated travel; support richer dynamic state over time.
- Cinematography: automatic shot selection and editing, blocking/framing, occlusion checks and repair, editable camera override, continuity and pacing.
- Audio: optional multilingual speech providers, text bubbles/subtitles selectable independently, synchronized face animation, sound effects and music from original or properly licensed sources.
- Rendering: deterministic fixed-rate offline sampling, preview/final presets, incremental scene caching, validated MP4/audio export, resource limits and resumable jobs. Windows support and modest GPU operation are first-class; optimize based on measured results.
- Extensibility: reusable capability/asset/style/speech interfaces and explicit validation. Avoid hardcoded narrative templates or assuming one specific game design. Reject unsupported material features rather than faking results.

## Current scope and future acceptance
Current milestone is World Factory V2 with constrained English, basic character posing/combat, five procedural stage types, and a Windows Godot/FFmpeg pipeline. This is an early prototype, not a production-ready unrestricted text-to-movie system. Current limits, commands and evidence are in [HANDOFF.md](HANDOFF.md). Future milestone acceptance is defined in [ROADMAP.md](ROADMAP.md) and [QUALITY_GATES.md](QUALITY_GATES.md).

A milestone is complete only when specified acceptance tests pass and evidence distinguishes native planning/tests, Godot headless smoke, actual graphical rendering and user-facing output quality. Do not claim production readiness before the diverse one-minute benchmark and local resource measurements pass.
