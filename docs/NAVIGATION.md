# Spatial navigation

Set the optional scene field `"navigation": true` to route existing move actions around static scenery and set assets. Without this flag, existing scenes retain their original linear movement. The Godot demo resolves generated layout once, then passes those same placements to the native compiler and renderer.

The native navigator uses a deterministic 0.5 m grid, A* search, exact segment-to-circle clearance checks, and line-of-sight waypoint simplification. It preserves move begin/end ticks and destination by splitting the movement into timed segments. Unreachable endpoints, impossible routes, and insufficient ticks fail compilation instead of silently crossing an obstacle.

The demo uses a 20 m square ground plane, a conservative 0.85 m actor clearance and circular footprints for trees, rocks, and all set assets (including rotated assets). Buildings are treated as solid footprints; interior navigation, elevation, dynamic actor/object avoidance, collision physics, camera obstacle integration, speed limits, smooth turns and semantic interactions such as sitting or opening doors are not implemented. This is opt-in and limited to 256 moves and 256 obstacles. Direct bridge callers must resolve layout before compiling a navigation-enabled scene.

The regression suite tests repeatability, continuous segment clearance, preserved timing, blocked endpoints and unreachable paths. A successful native test does not establish visual quality; a Godot render is still required.
