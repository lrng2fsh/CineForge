# Combat animation

CineForge's renderer-independent MovieIR supports original, non-graphic voxel action choreography. The capabilities are data-driven; no per-story workflows or external animations are required. Animation V3 Slice D refined the authored timing and hand attachment while retaining the Combat V1 contract and existing JSON fields.

## Windows: generate a 15-second action sequence
Update `feature/asset-factory`, then from the repository root:
```powershell
Set-ExecutionPolicy -Scope Process Bypass
& .\scripts\generate-windows.ps1 -Prompt 'A zombie meets a hero. The hero draws a sword. The hero strikes the zombie. The hero blocks the zombie. Next scene. The hero dodges the zombie. The hero says "Stay back!"' -Duration 15 -Godot 'C:\work\dev\tools\Godot_v4.3-stable_win64_console.exe'
```
Do not skip the native Godot build on the first run after a native update: the GDExtension exposes the semantic pose samples. Subsequent runs can use `-SkipNativeBuild` when the DLL is current. Output is `build/story/movie.mp4`. Use `-PlanOnly` to test without Godot or FFmpeg.

## Capabilities and contract
- `draw_sword`: one-handed draw gesture; the procedural sword becomes visible at mid-beat and stays equipped. It is parented to the actor's named `right_hand` socket through `rig_map`; every frame resets its local grip transform and repairs a stale parent, so the sword follows the arm/hand instead of floating. No repeated draw of an already equipped sword.
- `strike`: target-directed exchange with authored anticipation, contact, follow-through and settle phases. The attacker shifts weight back briefly, then gets a bounded forward lunge; the defender's reaction starts at contact, peaks, and decays to exact zero at the window end. The lunge is capped so the visual root offset cannot close the validated ground separation below 0.8 units. Unarmed actors use the same rig channels without a sword.
- `block` and `dodge`: the actor is the defender and the target is the attacker; a coordinated attack plus guard or lean/visual avoidance. Guard and dodge rise, hold and recover with distinct root/leg offsets. A defended action never produces landed-strike recoil.
- `fall` / `recover` remain explicit separate actions. A strike never infers health, casualty or death; a scripted defeat is authored with `fall` and optionally restored with `recover`.
- Actors with `zombie: true` use a forward-arm idle and shortened leg swing. Planner sets this for the zombie role. `sword: true` in a scene's actor entry represents initial equipment.
- Combat actions accept actor, target (except draw), begin/end ticks, and the existing destination field (unused, set to `[0,0,0]`). They expand through the capability registry into CombatIR; native compiler validates actors, range (0.8-1.6 units on the same level) and timing, rejects overlapping combat or involved movement/waves, and leaves ground positions stationary. The target's defense is specified in the action, not inferred from collisions.
- Both participants face each other during an exchange. Combat facing persists after the exchange until a newer explicit facing, movement or exchange begins, avoiding a snap back to stale pre-combat yaw.
- Text director emits appropriate facing for both participants; equipment persists across same-location scene boundaries. Explicit scenes may use initial sword flags at new locations. The automatic camera chooses wide framing during exchanges; explicit user shots can still override it.
- Text action beats use at most 30 ticks for draw and 45 ticks per exchange at 30 fps, leaving the remainder of longer beats for recovery/idle; total planned movie duration still matches the requested frame count.
- Dodge lean, lunge, recoil and push-back are bounded authored pose channels, not physics-driven root motion. There is no collision-confirmed hit, health system, IK, fighting simulation, audio or VFX. Impacts remain non-graphic placeholder poses.

## Validation
Native `combat_tests` and `animation_tests` cover draw timing, persistent equipment, phase curves, minimum-range lunge suppression, bounded root offsets, target facing and post-combat facing release on movement, rapid sequential exchanges with role swaps, movement before/after combat, cross-scene state reset, strike versus block/dodge outcomes, planned fall/recover defeat, deterministic finite poses, camera coverage and invalid ranges/conflicts/targets. `integrations/godot/demo/visual_smoke.gd` independently checks hand-socket parenting, sword following, stale-parent repair and reset. `examples/combat.json` and `examples/combat-exchanges.json` are the two combat encounter fixtures; local stream, decode, timing and sampled-frame evidence is recorded in [EXPERIMENTS.md](EXPERIMENTS.md).
