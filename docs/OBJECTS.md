# Persistent objects
Native object timeline supports pickup, carry, exchange and drop with stable IDs, exclusive ownership and proximity checks. Events are deterministic at fixed ticks. Carry uses a procedural hand offset, not skeletal IK. Drop places the object near the actor; no physics simulation. JSON and Godot integration pending. Tests cover ownership transfer, motion and invalid pickup.

JSON/Godot adapter now accepts optional objects and object_events arrays. Each event has tick, kind, object, actor and optional recipient. The demo carries a gold voxel parcel, transfers it and drops it. Object events are a separate typed timeline, not yet registry-dispatched. Visual verification pending.
