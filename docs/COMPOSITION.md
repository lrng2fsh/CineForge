# Automatic camera composition and repair

Automatic shots score candidate angles around the target using approximate spherical scenery bounds from stage props and, for stage-aware calls, conservative stage obstacle discs. Obstruction line-of-sight and camera proximity/penetration penalties are combined with a small angle penalty; candidates remain on the original world-Z side. Clear original angles are preserved. Prop-only `compose_camera(camera,target,props)` remains available for compatibility; `compose_camera(camera,target,props,obstacles)` adds obstacle awareness.

The Godot bridge applies obstacle-aware composition to automatic shots on every frame. For explicit JSON shots, manual framing is preserved by default; set `"repair": true` on a shot to run the same obstruction repair on that shot's frames, repairing cases where a tree or stage obstacle blocks the subject while keeping the authored distance/side as the starting angle. Camera framing and shot timing remain deterministic for a given scene/seed/stage.

Per-frame angle selection can still change angle abruptly as actors move; true mesh-level occlusion, swept collision repair, full temporal smoothing and arbitrary world configuration remain future P4/P7 work. Native tests cover props, obstacle LOS/penetration and editable shot framing; rendered evidence is in [EXPERIMENTS.md](EXPERIMENTS.md).
