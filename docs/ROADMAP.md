# Prioritized roadmap

Updated at World Factory V2. See HANDOFF.md for source/CI evidence, QUALITY_GATES.md for standards, and ANIMATION_V3.md for the detailed next feature milestone. Completed means implemented prototype behavior, not production-ready or fully rendered verification.

| Priority | Milestone | State | Exit criteria |
|---|---|---|---|
| Done | Native core, Godot adapter, Windows MSVC build/render separation | Implemented | Preserve original user-rendered voxel demo and CRT alignment |
| Done | Procedural asset/world factories, navigation and object interactions | Implemented prototypes | Seeded geometry, basic navigation, validated native actions |
| Done | Restricted text director, multi-scene, dialogue/camera, optional providers | Implemented prototypes | Valid structured plans and headless playback; external providers not yet verified |
| Done | Combat V1 / World Factory V2 | Implemented prototypes | Native and Linux headless tests pass; Windows graphical validation pending |
| P0 | Local verification and test consolidation | Done (2026-12-19) | 16 native CTest targets pass in Release, local adapter smokes green, real demo/combat/world-story movies probed and sampled, 720p contract fix and evidence in EXPERIMENTS.md |
| P1 | Animation Engine V3 (slices A–D) | In progress (A, B done 2026-12-19; C, D pending) | Semantic pose channels, locomotion/jump/fall/recovery, gaze/blink/expression, choreography/attachment refinements with verified clips |
| P2 | Character Factory V3 and authorized asset import | Planned | Distinct reusable character recipes, outfit/accessory variation, role/joint/attachment contract, safe image reference/texture and mesh import, consistent IDs and voice; don't promise automatic 2D-to-3D geometry until tested |
| P3 | Scene/world continuity and action expansion | Planned | Single validated source of continuity truth, richer casts/entry/exit, object events, ownership, dynamic state and revisits, obstacle-aware travel, new worlds without hardcoded scripts |
| P4 | Cinematography and post-production | Planned | Action-aware shot scores, occlusion/framing repair, emotional pacing and camera continuity, editable shots, fades/cuts/transitions, deterministic visual FX (rain/fire/smoke/particles), configurable lighting/weather, balanced GPU budget |
| P5 | Audio and multilingual dialogue | Planned | Test Piper and opt-in external speech, language/voice registry including Hmong feasibility review, subtitle/bubble/audio toggles, sound effects/music with provenance, phoneme/viseme or validated approximate lip-sync, per-clip audio normalization and AV mux tests |
| P6 | Autonomous story director/planning and repair | Planned | Optional interchangeable local/remote text planners, structured versioned story/cast/scene graph, capability discovery, generic decomposition and validation/repair, unsupported intents reported honestly; no mandatory LLM and never run generated code |
| P7 | Render pipeline reliability and optimization | Planned | Isolated render jobs, manifests/scene hashes including dependency/build settings, safe cache/resume, preview/final render presets, exact ffprobe validation, memory/time reports on 6 GB GPU, release packaging; performance work may be pulled into earlier milestones to remove blockers |
| P8 | Low-poly and 3D cartoon style providers | Planned | Shared semantic rig/animation contracts, articulated rigs/materials/models, original or user-authorized assets, optional rig/texture import; same scene interpreted in voxel and new style, no engine rewrite; validate camera and animation equivalence |
| P9 | Creator-facing workflow and benchmarks | Planned | Text input, story preview/editing, character/style/world library, preview/final rendering controls (CLI first, optional GUI only after pipeline stable); 20 independent 60-second challenge stories, measured quality/latency, documented failures and reproducible release |

Iterate on reliability and architecture throughout. Do not wait until P7 to repair output corruption or until P9 to add quality metrics. For a feature with difficult dependencies, isolate an experiment and recover or defer it explicitly. Avoid changing art style, adding cloud infrastructure or launching a UI before the local workflow works. No per-story hardcoded templates.
