# Combat animation V1
CineForge's renderer-independent MovieIR now supports original, non-graphic voxel action choreography. The capabilities are data-driven; no per-story workflows or external animations are required.

## Windows: generate a 15-second action sequence
Update feature/asset-factory, then from the repository root:
```powershell
Set-ExecutionPolicy -Scope Process Bypass
& .\scripts\generate-windows.ps1 -Prompt 'A zombie meets a hero. The hero draws a sword. The hero strikes the zombie. The hero blocks the zombie. Next scene. The hero dodges the zombie. The hero says "Stay back!"' -Duration 15 -Godot 'C:\work\dev\tools\Godot_v4.3-stable_win64_console.exe'
```
Do not skip the native Godot build on the first run after this update: the GDExtension now exposes additional pose sample fields. Subsequent runs can use `-SkipNativeBuild` when the DLL is current. Output is `build/story/movie.mp4`. Use `-PlanOnly` to test without Godot or FFmpeg.

## Capabilities and contract
- `draw_sword`: one-handed draw gesture; procedural sword becomes visible at mid-beat, stays attached to right arm. No repeated draw of an already equipped sword.
- `strike`: target-directed windup, forward swing, recovery and timed non-graphic target recoil. Unarmed actors use the same rig channel without a sword.
- `block` and `dodge`: the actor is the defender and the target is the attacker; a coordinated attack plus guard or lean/visual avoidance. No recoil for a defended action.
- Actors with `zombie: true` use a forward-arm idle and shortened leg swing. Planner sets this for the zombie role. `sword: true` in a scene's actor entry represents initial equipment.
- Combat actions accept actor, target (except draw), begin/end ticks, and the existing destination field (unused, set to [0,0,0]). They expand through the capability registry into CombatIR; native compiler validates actors, range and timing, rejects overlapping combat or involved movement/waves. Positions stay on the same level and within 0.8–1.6 units for an exchange. The target's defense is specified in the action, not inferred from collisions.
- Text director emits appropriate facing for both participants; equips carry across same-location scene boundaries. Explicit scenes may use initial sword flags at new locations. Auto camera chooses wide framing during exchanges.
- Text action beats use at most 30 ticks for draw and 45 ticks per exchange at 30 fps, leaving the remainder of longer beats for recovery/idle; total planned movie duration still matches requested frame count.
- Dodge lean and lateral shift are visuals, not a physics-driven root-motion change. There is no collision-confirmed hit, health/defeat state, IK, actual fighting simulation, audio or VFX in this milestone. Explicit shots can override automatic combat framing.

## Validation
Native tests check draw timing, persistent equipment, windup, recoil, successful defenses, zombie flag, pose reset, camera coverage, bad ranges, conflicts, invalid target, scene continuity and serialized actions. `examples/combat.json` is generated from the planner and used by Windows/Linux Godot CI. Local checks: all 15 C++ test suites passed; Godot 4.8 headless visual smoke and main script parse passed. Godot 4.3 GDExtension build and rendered MP4 are pending CI/local user validation. The previous Windows planner CI failure was due to Windows-latest installing VS 2026; C++ CI now targets Windows-2022 to match the scripts.
