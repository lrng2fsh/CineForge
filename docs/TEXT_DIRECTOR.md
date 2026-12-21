# Text-to-movie milestone: local director
The renderer-independent C++20 planner compiles a constrained English action script into the existing story JSON / MovieIR format. It is not a general-purpose language model. No generative video models, API key, or third-party JSON library are required for local mode.

## Windows usage
From the repository root, with Godot and FFmpeg installed:
```powershell
Set-ExecutionPolicy -Scope Process Bypass
& .\scripts\generate-windows.ps1 -Prompt 'A hero meets a zombie. The hero says "Stay back!". The zombie says "Grrrr!". Next scene. The hero waves.' -Duration 12 -Godot 'C:\work\dev\tools\Godot_v4.3-stable_win64_console.exe' -SkipNativeBuild
```
Output: `build/story/movie.mp4`. Remove `-SkipNativeBuild` if the Godot extension has not been built or is out of date. `-Output path.mp4` copies the result to an existing parent folder. `-PlanOnly` skips Godot and FFmpeg entirely and writes `build/director/story.json`. The small native planner is built incrementally in `build/director`, separate from godot-cpp.

In Windows PowerShell, run the script directly (with execution policy permitting), e.g. `& .\scripts\generate-windows.ps1 -Prompt $prompt -PlanOnly`, to avoid loss of embedded quotation marks when launching a nested powershell.exe. The prompt can contain periods or newlines inside dialogue. For native CLI, use `cineforge plan --prompt-file prompt.txt --duration 12 --output story.json` (UTF-8 with optional BOM).

## Local language
- Introduce named characters before actions: `A zombie named Zed. A villager named Ada.` Otherwise names or single-word roles are introduced on first use. Actor IDs are case-insensitive ASCII names; quoted dialogue may be UTF-8.
- Actions: `Ada meets Zed.`, `Ada approaches Zed.`, `Ada faces Zed.`, `Ada looks at Zed.`, `Ada looks happy.`, `Ada looks worried.`, `Ada looks angry.`, `Ada looks surprised.`, `Ada looks sad.`, `Ada looks neutral.`, `Ada walks left.`, `Ada walks right.`, `Ada runs left.`, `Ada runs right.`, `Ada jumps.`, `Ada falls.`, `Ada recovers.`, `Ada waves.`, `Ada waits.`, `Ada says "Hello!"`.
- Looks and expression: `looks at <actor>` resolves head/gaze toward the target (rejected if missing/self, too close, or behind the allowed angular range) and clamps head yaw ±1.1 rad, pitch ±0.6 rad and gaze offsets ±1. `looks <expression>` sets one of the five bounded facial expressions or `neutral` with smooth fade in/out and reset to neutral; intensity is available in JSON via `destination[0]`. Idle blinking is automatic and deterministic per actor id.
- Motion state: `Ada jumps.` caps at 30 ticks; falls and recovers cap at 24 ticks. `Ada falls.` marks the actor downed; while downed only `says`, `waits`, `recovers` and `looks ...` (gaze/expression) are accepted, and the downed flag persists across scene cuts until recovery.
- Combat: `Ada draws a sword.`, `Ada strikes Zed.`, `Ada blocks Zed.`, `Ada dodges Zed.` First bring actors close with `Ada meets Zed.` A block or dodge is one coordinated exchange in which the target attacks; strikes, blocks and dodges are authored with anticipation/contact/recoil/recovery poses and wide framing. Defeat and recovery remain explicit `Ada falls.` / `Ada recovers.` actions. See [Combat](COMBAT.md).
- `Next scene.` starts another clip at the same location. Use `Scene in village named haven at dusk.` to change location and lighting (see [World Factory](WORLD_FACTORY.md)). All cast members are present throughout; positions and explicit facing persist across consecutive same-location scenes, while sword equipment and appearances persist across location cuts. Actions are sequential, with at least one second per action plus scene boundary frames. At 30 fps, the planned total frame count is exactly duration × 30; actual encoded movie duration is not yet measured.
- Bounds: 2–300 seconds, up to five actors, 128 clauses. All movement is on the central action corridor, with scenery and stationary actor clearance validated. Unsupported verbs, blocked movement, unknown syntax, and insufficient duration fail explicitly.
- Zombies use a green procedural appearance and extended-arm shamble. The local director has basic sword/hand combat, but no other weapons, continuous day/night cycle, action semantics beyond the grammar, speech synthesis or arbitrary plot expansion. Dialogue bubbles use the existing renderer; speech can be added separately using the existing speech tooling.

## Optional prompt translator
For freer natural-language input, explicitly select an OpenAI-compatible chat-completions endpoint that accepts a model and messages and returns choices[0].message.content:
```powershell
& .\scripts\generate-windows.ps1 -Director ChatCompletions -DirectorEndpoint 'http://localhost:11434/v1/chat/completions' -DirectorModel 'YOUR_INSTALLED_MODEL' -Prompt 'Create a short friendly encounter between a villager and a zombie' -Duration 15 -PlanOnly
```
The endpoint receives the prompt and supported grammar. Configure `CINEFORGE_DIRECTOR_API_KEY` in the environment if the endpoint requires a bearer token; local mode has no network access. The endpoint is opt-in, restricted to HTTPS or loopback HTTP. Only its returned action text is parsed by the native planner; nothing generated is executed as code. Review the action script (`build/director/prompt.txt`) and story JSON before rendering. Compatibility with live model servers is not yet verified. The example does not imply that a model has been installed.

## Verification
The C++ unit tests cover independent prompts, appearance, escaping, deterministic output, scene count, position and yaw continuity, frame budget and unsupported inputs, plus combat choreography and sword continuity. The standalone CLI is included in the existing CMake CI. Windows CI also invokes the plan-only wrapper. Full multi-scene graphical rendering and external provider calls require separate runtime validation.
