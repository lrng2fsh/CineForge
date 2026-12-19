# Experiments
E001: procedural humanoid and fixed-time walk; test endpoint, sample count and invalid duration. E002: render 60-second 1080p/30fps movie with no manual per-movie assets; target under 120 seconds render time on documented hardware, not yet measured. E003: same semantic story across voxel and low-poly providers. Record hardware, commit, seed, timings and failures.

- Text Director V1: compiled the planner and unit tests with GCC C++20; checked distinct prompts, deterministic serialization, exact planned frame counts and rejection of unsupported combat. Windows PowerShell execution, model endpoint integration and multi-scene graphical movie export are not verified in this environment.

- Combat V1: all 15 native tests pass with GCC C++20, including combat invariants; Godot 4.8 headless visual smoke and main script parse pass. Cross-platform CI exercises the generated combat fixture with the native bridge; graphical MP4 still requires validation.

- World Factory V2: generated a six-scene 24-second plan revisiting the same village in different lighting. Native stage tests cover seed determinism/clearance/geometry budgets; Godot 4.8 headless visual smoke passed. Graphical render, fog appearance and GPU performance remain unverified.
