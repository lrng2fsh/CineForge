# Decisions
ADR-001: C++20 independent core; Godot adapter rather than engine fork. ADR-002: optional LLM emits validated data only. ADR-003: original voxel assets, canonical anatomy and interchangeable styles. ADR-004: fixed-time timeline; cross-platform bitwise determinism not assumed.

ADR-005: Keep procedural surface materials, lighting and face presentation in the Godot adapter; retain the native geometry and animation interface. Prefer the Compatibility renderer until GPU benchmarks justify a more demanding mode.

- Text Director V1: keep deterministic English-to-MovieIR compilation in C++ (no inference dependency). Free-form translation is an opt-in, external chat-completions provider returning the same restricted grammar, never executable code. Limit the initial action space to capabilities actually rendered; reject unsupported story beats. Separate planner and Godot native builds.

- Combat V1: authored exchanges are deterministic data with explicit outcome and timing. Keep the native timeline renderer-independent, procedural weapon attachment and stylized pose visualization in Godot. Do not claim hit collision or injury simulation. Preserve equipment by stable actor ID across consecutive same-location scenes.

- World Factory V2: generate deterministic bounded sets in the renderer-independent core and pass those same recipes to navigation, rendering and prop-based camera composition. Named locations use stable seeds; lighting is independent of geometry. Treat transitions between locations as scene cuts with fresh stage blocking, not simulated travel or restored arbitrary dynamic state.
