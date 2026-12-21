# Planner contract, capability discovery and repair

The local planner remains the required deterministic path: constrained English -> native `TextStory` -> story JSON with explicit `"schema":"cineforge.story.v1"`. The resolver accepts legacy story JSON without `schema` for compatibility, validates a supplied schema and preserves it in resolved output. User prompts, optional remote planner output and generated scripts are always data validated by native code; generated code/commands are never executed.

## Capability discovery
`cineforge capabilities [--output PATH]` emits `cineforge.capabilities.v1`: native built-in actions (17), biomes, times/weather, object events, dialogue modes, grammar examples, max actors/clauses, duration bounds and `story_schema`. The Godot bridge exposes the same data through `capability_manifest()`; `character_smoke.gd` checks schema/action/biome/limit consistency. The remote planner prompt in `scripts/generate-windows.ps1` is generated from this discovered manifest instead of a separate hard-coded capability list.

## Validation/repair and optional remote planners
- `cineforge validate-script --prompt-file PATH --duration SECONDS [--output REPORT]` runs the native planner and emits `cineforge.script-validation.v1` (`ok`, `error` or scene/action/actor/object/dialogue/frame counts). It exits 0 for valid scripts and 1 with a structured error report for invalid/unsupported scripts, without executing anything.
- `scripts/generate-windows.ps1 -Director Local` uses the deterministic local planner. `-Director ChatCompletions` optionally sends the prompt to an HTTPS or loopback HTTP endpoint; no network call occurs unless explicitly selected. The response is size-bounded, validated natively, and if invalid can trigger **one** bounded repair request containing the validator error; a second invalid response or `UNSUPPORTED` fails clearly. A fake loopback server test confirmed invalid response -> validator error -> repaired valid script -> planned story JSON.
- Capabilities not represented by the constrained language are reported honestly as unsupported (local parser error or remote `UNSUPPORTED` reason). No mandatory LLM, no generated code execution, no per-story templates.

## Known limits
P6 continues to need broader generic decomposition for long-form/multi-objective prompts, alternative planner adapters beyond constrained-script translation, and richer plan-level repair strategies; current local and remote paths share the constrained action-script contract.
