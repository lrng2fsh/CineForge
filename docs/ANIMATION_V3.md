# Next milestone — Animation Engine V3

**Status: planned, not implemented.** Start after P0 baseline in HANDOFF.md. Preserve all existing features; introduce small tested slices rather than a monolithic animation rewrite. C++ controls motion intent/timing and Godot maps it to the visible rig. This specification is intentionally detailed so a medium-reasoning coding agent can implement it incrementally.

## Slice A — Semantic rig and composable pose channels
- Inventory existing ActorIR/ActorSample, pose/move/combat fields, native timeline, character geometry and combat_rig.gd. Define explicit renderer-neutral pose channels (root translation/yaw, locomotion gait, torso lean, arm/leg joints, head look, expression, hand attachment), with units and neutral defaults. Preserve existing fields/JSON or version/migrate explicitly.
- Add deterministic animation clips/keyframes or curve functions, interpolation/easing, blend weights, action duration and channel ownership. Layer locomotion, facing, speech and compatible upper-body gestures; incompatible actions fail clearly. Define precedence for combat/airborne/defeat versus gait, and reset every channel after its active window. No accumulating rotations across renders.
- Godot adapter consumes generic pose samples. Map canonical named parts/joints to current voxel pivots. Extract mapping/attachment out of story-specific branches; keep voxel asset appearance and old sword/parcel behavior. Later versions can add joint articulation and proper IK; do not claim IK now.
- Tests: clip boundaries, interpolation and blend continuity, finite values, repeated identical compile, old demo positions/attachment/action samples preserved, nonconflicting and rejected conflicting action combinations. Add visual smoke for pose reset independent of native DLL.

## Slice B — Running, jumping, fall/recover
- Extend capability registry with typed run/jump/fall/recover data (and explicitly expose allowed grammar once rendering supports it). Use existing route/nav geometry; validate ground clearance, duration, speed, jump apex, landing and actor overlap. Root motion on Y must be explicitly represented and reconcile grounded navigation. Reject impossible paths/time instead of silently faking movement. Start with simple deterministic arcs and staged obstacle-free jumps; do not imply general physics.
- Running uses faster gait and appropriate arm/torso motion; design movement speed bounds relative to duration. Jump begins/ends at expected ground position and has visible vertical motion; landing transition settles. Fall/downed and recovery are explicit stateful cinematic actions; no active walking/striking while downed unless supported intentionally. A defeat animation is non-graphic and must not silently infer casualty/death from a scripted strike.
- Propose supported text sentences and validate e.g. `Hero runs left.`, `Hero jumps.`, `Hero falls.`, `Hero recovers.`. First make each native and adapter path work before changing optional provider grammar. Avoid hard-coded actor names/plots.
- Tests: exact tick durations, endpoints, apex, bounded speed, obstacles, conflicting movement/airborne/combat actions, recovery state, continuity across compatible scene cuts. Verify no foot/root drift beyond intended movement. Render a short distinct fixture and a second unrelated prompt.

## Slice C — Head and emotion
- Define neutral/default expression and initial set (happy, worried, angry, surprised, sad) as bounded semantic channels. Add gaze target, blinking with deterministic per-actor timing/seed, head yaw/pitch clamps, basic brow/eye/mouth poses. Keep dialogue openness and expression independent so speech does not overwrite the whole face. Use the current original facial geometry and improve it without changing head placement or occluding bubbles. Explicitly handle missing target or impossible angular ranges.
- Render both close-up and wide-shot validation for multiple character appearances. Check that eyes/mouth remain anchored to the head, gaze follows target, blink and expression return to neutral, and mouth opens with existing speech cues. Validate no changes to optional speech modes and support no-audio use.

## Slice D — Combat animation refinement
- Improve anticipation, readable contact/recoil and recovery while retaining authored outcomes. Implement correct hand attachment through rig mapping so sword follows hand and props aren't left floating. Coordinate attacks, block/dodge, target facing, root position and camera without violating stationary or range constraints. Later implement tested interaction-aware collisions/IK; non-graphic placeholder impacts only.
- Test rapid sequential exchanges, actors moving before/after combat, state reset across scenes and explicit defense/defeat outcomes. Render at least two different encounters and visually inspect both actors and sword.

## Completion evidence
- Each new verb has independent native tests, capability schema/grammar docs, invalid input tests and deterministic adapter mapping. Prior regression cases pass across platform CI.
- At least one 15–30s original scene demonstrates locomotion, a jump/landing, expressive look/speech, and combat or interaction with no story-specific code. A second unrelated prompt exercises the same capabilities. Real rendered clips checked for duration/framing/pose quality, with logs and measurements in EXPERIMENTS.md.
- Baseline voxel style and old scenes remain compatible; clear known limitations, no claimed real physics, IK, full lip-sync or unrestricted narrative understanding without evidence.
- Update ROADMAP after each slice. Continue to P2 only after measured quality is acceptable or an explicit blocker is documented.
