# Multi-scene continuity

The native story resolver (`engine/story_document.hpp`, CLI `cineforge resolve-story`) is the single validated source of continuity for multi-scene story JSON. `scripts/render-story.ps1` runs it before scene hashing/rendering and no longer maintains a PowerShell copy of continuity rules. Each scene remains a complete MovieIR scene document; the resolved output in `build/story/resolved-story.json` contains the same scenes with continuity state applied. Native `compile_story` uses the same continuity helpers.

## Rules

- The story root accepts `appearances` and `scenes` (1-128). Root appearances are copied to every scene; scene IDs must be unique, all scenes share FPS, and a location keeps its biome and seed (time/fog may change).
- Actors keep sword, downed and zombie state across scene cuts and location changes. Last position and facing are stored per location: consecutive same-location scenes and revisits restore them. A scene may omit an actor (exit); re-entry at a known location restores its stored spot. A first appearance at a location needs an explicit `start`. An explicit `face` action at tick 0 overrides inherited facing; otherwise the resolver injects a short face action at ticks 0-1.
- Unowned objects keep a per-location position. They cannot appear at another location unless carried; listing one there rejects. Owned objects follow their owner across scenes/locations and may omit `position`; if an owned object is listed, its owner must be in that scene. `owner` may be declared only on first introduction; later ownership changes require validated `pickup`/`drop`/`exchange` events.
- `"navigation": true` resolves routes through the same stage obstacles, `set_assets`, `layout` and `route_movie` path as the Godot bridge before extracting actor end state.
- Invalid JSON, unknown fields/actions, out-of-range values, ownership violations, blocked routes, malformed events and bounds fail with a nonzero CLI exit and a scene-specific message.

The resolver stores only validated state used by existing rendering fields (`start`, flags, object `position`/`owner`, injected facing action); it does not add story-specific commands or execute scripts. Explicit mid-scene cast visibility/entry animation, larger planner casts, arbitrary narrative variables and production render resume remain future P3/P7 work.
