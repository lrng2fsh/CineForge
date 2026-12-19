# Persistent objects
Native object timeline supports pickup, carry, exchange and drop with stable IDs, exclusive ownership and proximity checks. Events are deterministic at fixed ticks. Carry uses a procedural hand offset, not skeletal IK. Drop places the object near the actor; no physics simulation. JSON and Godot integration pending. Tests cover ownership transfer, motion and invalid pickup.
