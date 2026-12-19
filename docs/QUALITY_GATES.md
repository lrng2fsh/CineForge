# Quality gates and benchmarks

These are proposed development acceptance criteria, not claims of current performance. P0 establishes the measured baseline. Use the current 6 GB Windows workstation first, then CI and other machines.

## Layered validation checklist
| Layer | Pass criteria |
|---|---|
| Native | Full CTest suite in Release on Windows; CI across Linux/macOS/Windows. New capabilities tested for success and invalid input, deterministic same-seed output, no NaN/Inf, bounded memory/action count, exact timeline frame count, channel conflict and continuity. |
| Plan/JSON | Valid story JSON and explicit schema/action validation; supported features actually represented, unsupported requests rejected; unrelated prompts exercised, preserve stable IDs and style-agnostic semantic data. |
| Native bridge | Current staged DLL loads in Godot 4.3, headless smoke exits successfully for default/navigation/combat/world fixtures and new independent scene. Debug and Release MSVC CRT match. |
| Render/output | Real graphical render decodes end-to-end, expected fps/resolution/frame count, duration within one frame of plan unless a documented encoder constraint is fixed, audio stream and sync verified if requested. Detect black/empty frames, invalid clips and rendering failures. |
| Visual review | Inspect frames, full playback and dialogue/camera timing. No unintended actor/prop intersections, clipping, camera occlusion, flipped orientations, missing geometry, stuck poses or unreadable text; intentional stylized exceptions documented. Headless results are not graphical evidence. |
| Stability and performance | Capture machine specs, renderer, resolution, fps, build/plan/render/encode wall times, process memory and peak GPU memory if accessible. Incremental changes should avoid full Godot binding recompiles and unnecessary re-renders. Document regressions and compromises. Begin at 720p/30fps Compatibility; preview lower resolutions/fps only after timing contract is explicit. |
| Reproducibility | Same input + seed + verified engine build/settings reproduces semantic geometry and timeline. Cache invalidates on all relevant dependencies; don't claim bitwise pixel determinism across GPUs. |
| Security/licensing | Never execute LLM output. Validate sizes/paths/types/ranges, no uncontrolled network calls or shell injection, no source/assets without provenance. No secrets, user videos or huge build artifacts in Git. |

A change is accepted only for levels actually exercised. If graphics or a provider is unavailable, state the remaining gate instead of claiming full completion.

## Baseline benchmark
- Render the 4-second legacy demo, 15-second combat, and 24-second world story. Measure both cold and warm build/render cases separately. Inspect all scene boundaries, dialogue overlays and sword state. Record file hash/path under `build/` privately rather than committing videos.
- Keep actual benchmark machine/model/driver/Godot version and exact Git commit. Use FFprobe (count frames if needed), FFmpeg decode, timed builds and screenshots/contact sheet. Caching is not a valid performance measurement unless clearly labeled.
- Set quality/performance improvement targets after baseline. Prior aspiration in early experiments was 60-second 1080p/30fps in under 120 seconds; this is an unverified stretch goal, not a requirement on 6 GB hardware.

## Diverse one-minute challenge (later release gate)
Build a checked-in manifest of 20 original independent story prompts with expected capabilities, duration, shot/scene constraints and acceptance checks. No per-story engine code. Include, at minimum:
1. Delivery/hand-off dialogue.
2. Forest zombie encounter.
3. Village defense with named actors.
4. Two characters with conflicting objectives.
5. A peaceful meeting by a river.
6. Mountain travel.
7. Interior conversation.
8. Sunrise-to-night time progression.
9. A return to a named location.
10. A chase with obstacle navigation.
11. A jump and recovery.
12. A character who drops and retrieves a prop.
13. An emotionally expressive apology.
14. A humorous misunderstanding.
15. A crowd or group event (after cast expansion).
16. A non-human character with style-appropriate motion.
17. A quiet non-dialogue story.
18. A multilingual conversation with subtitles/speech.
19. A mystery requiring coherent scene continuity.
20. A story rendered in two distinct supported visual styles.

For currently unsupported features, capture explicit failure as baseline; don't rewrite the prompt to hide missing capability. Add cases as features land. For the mature engine, all 20 should generate distinct coherent films without code changes between prompts, with manual visual review and logged failures, performance and quality. User chooses whether any failed gate is acceptable for a release.
