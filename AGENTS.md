# CineForge — development rules

Read [docs/HANDOFF.md](docs/HANDOFF.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/ROADMAP.md](docs/ROADMAP.md), [docs/QUALITY_GATES.md](docs/QUALITY_GATES.md) and the specification for the current milestone before coding. The first local task is P0 in the handoff, then [Animation V3](docs/ANIMATION_V3.md). Older milestone notes may describe historical limitations; the handoff and actual code are authoritative.

## Product invariants
- Build a reusable, autonomous text-to-cinema engine, not a collection of prewritten movies. Keep the C++20 core renderer-independent, deterministic for a given validated input/seed, and testable without Godot or an LLM.
- Default to original procedural art; do not recreate specific commercial game assets, import unlicensed assets/code, or add generative video/mandatory inference dependencies. Evaluate and record licenses before integrating dependencies. The optional LLM plans typed data; never execute generated scripts or shell commands as movie instructions.
- Extend a generic action/capability registry and versioned MovieIR. Define preconditions, channels, validation, timing, continuity and renderer mapping; reject unsupported input with a clear error rather than silently ignoring it.
- Preserve existing JSON, prompts, demo render, stable IDs, 30-fps frame contract, selectable speech/bubbles, named worlds and user assets. Introduce incompatible schema changes only via explicit migration/versioning. Original voxel look remains available when adding styles.
- Optimize for the user's Windows workstation with 6 GB VRAM. Prefer incremental builds, bounded scene complexity, and low-cost previews; measure on actual hardware before promising performance.

## Work loop
1. Inspect current branch, worktree and CI before editing; preserve user changes. Do not overwrite local examples or generated media. Work in small reversible milestones with focused tests.
2. Run native tests and appropriate Godot integration smoke tests. Run a local graphical movie when changing visible behavior; inspect sampled frames and playback, not only exit codes. Distinguish planned, compiled, headless and rendered results.
3. Keep build and render separate; use the staged native DLL only if current. Never run concurrent movie renders against the shared demo project.
4. Run regression fixtures alongside at least one independent prompt or scene for a new feature. Record commands, known limitations, measurements and results in docs/EXPERIMENTS.md; update capability/grammar documentation, ADRs when needed, and roadmap status.
5. Commit well-scoped changes after validation. Do not force-push, discard user work, merge to main, publish releases, incur cloud/API charges or change credentials without authorization. Use the active development branch or a clearly named follow-up branch.
6. Continue to the next prioritized milestone when it is safe and previous acceptance gates pass; stop only for a blocker requiring user input (permissions, credentials, data/license choice, hardware constraint, irreconcilable requirements). Report exact blockers, tested evidence and next steps. Never claim a feature works merely because code was written.

Use the lowest model/effort that can satisfy the test gates. Medium-reasoning Sol is the recommended baseline; escalate difficult native/renderer debugging or cross-cutting architecture rather than running maximum reasoning for routine work.
