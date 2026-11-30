# Roadmap and acceptance gates

As of 2026-11-30: Phase 0 complete (proposal submitted); all implementation gates pending. Dates below are targets, not completed work. Prioritize a working game over optional optimization. The syllabus lists presentation on 12/18; L10 p.6 labels presentation/demo 12/19, so confirm actual session date with teacher and target readiness by 12/17. Slides due 12/19 00:00, report 12/25 00:00 per course announcement.

| Gate | Scope | Evidence required | Status |
|---|---|---|---|
| 0 | Proposal/design | Submitted proposal | COMPLETE (user reported) |
| 1 | Foundation | CMake targets and presets; core builds without raylib; headless test via CTest; graphical smoke build on Linux if dependencies present; Mac window test pending owner; build docs and CI | PENDING |
| 2 | Playable prototype | Mouse steering, fixed-step world, camera, food, schooling/Boids, basic NPCs, brute-force baseline; deterministic fixture tests; owner can play and feed | PENDING |
| 3 | Gameplay | Three seamless zones, predator/prey, energy, reproduction toggle, shared evolution choices, regroup/boost, succession, milestones and sustained survival/defeat; automated scenarios and owner playtest | PENDING |
| 4 | Optimization | Grid equals brute-force neighbors; pool and double buffer with local events; conflict tests, single/parallel comparison, sanitizer evidence and reproducible benchmark | PENDING |
| 5 | Polish | Readable procedural creatures, zone transitions, HUD, pause/restart, debug overlay, visual and control verification on Mac | PENDING |
| 6 | Delivery | Release candidate, offline native demo, recording, citations, 5–7 slides, 4–8 page IEEE report, reproducible benchmark evidence | PENDING |

Suggested dates: Phase 1–2 by 12/3; Phase 3 by 12/8; Phase 4 by 12/12; Phase 5–6 by 12/17. Overlap only when it does not jeopardize acceptance. Cut optional effects, multiplayer, SoA/SIMD and elaborate species before core functionality. Preserve baseline and reviewable commits.

## Course demo requirements (L10 p.6)

5–7 slides; 5 minutes presentation + 3 minutes demo + 2 minutes Q&A. Slides cover project goal, flowchart, namespaces/classes and key functions. Play the game for two minutes, record the demo, provide test-accelerating backdoor keys (in this game, explicit local demo/debug controls, e.g. grant evolution points, spawn a colony, change depth; visibly label them and do not mix with normal progression or benchmarks). Ensure debug tools cannot contaminate benchmark fixtures. L10 p.7 lists Chun-Chen Wu as ninth in presentation order. Date discrepancy above is unresolved; check announcement.

## Gate report template

- Gate and scope; commit/PR; PASS / PASS_WITH_LIMITS / FAIL.
- Commands, environment, test counts and actual outputs; paths to artifacts.
- Manual Mac acceptance steps and PENDING items.
- Known flaws, tradeoffs, changed assumptions, next gate (do not start without owner review).
