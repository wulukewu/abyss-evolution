# Final report (IEEE)

`abyss-evolution-report.tex` (IEEEtran conference, two columns) and the built
`abyss-evolution-report.pdf`. Current length: **8 pages** (US letter, the same paper size as the
submitted proposal). Course requirement: 6-8 pages (L11 p.9, which replaces the 4-8 pages of the L1
syllabus). Page 8 is full, so any addition pushes the references onto a ninth page.

## Course requirements (L11 p.9) and where they are

| Requirement | Where |
|---|---|
| Abstract, Introduction | Abstract, Section I |
| Flowchart | Section III-A, Fig. 2 |
| Namespace, class, key functions | Section III-B, Fig. 3, Table IV; Listings 1-2 |
| Experiments with a YouTube link | Section VII (link in its first paragraph and in Section I) |
| GitHub link | Section I list and reference [5] |
| Doxygen link | Section I list and Section III-E |
| .exe folder (optional) | Section III-E: release `v2026.12.17` packages |
| Backdoor keys (L11 p.7) | Section III-D, Table V |

## Build

From the repository root, with a TeX image that has IEEEtran, TikZ, pgfplots and latexmk:

```sh
docker run --rm --network none --user $(id -u):$(id -g) -e HOME=/tmp \
  -v "$PWD":/repo -w /repo/docs/final/report abyss-docs:noble \
  latexmk -pdf -interaction=nonstopmode abyss-evolution-report.tex
```

Without Docker, run the same `latexmk` command inside `docs/final/report`.
After building, check the log: `grep -E "Overfull|undefined" abyss-evolution-report.log`.

## Sources of the facts

- Rules and design: the code under `src/` and `include/abyss/`, `docs/PHASE_7.md`.
- Performance (Tables VII-IX, Fig. 6): `docs/evidence/phase-7-perf/summary.csv`; the stage times of
  Table VIII and the candidate counts come from the profile (sixth, diagnostic) rows of `trials.csv`
  beside it, divided by the 180 timed ticks. For V2 the stage-4 time is the `dispatch_ns` column.
- Species (Table I): `species_table` in `src/ocean.cpp`; behaviors from `src/steering.cpp`,
  `src/combat.cpp` and `src/hunting.cpp`.
- Flowchart (Fig. 2): the frame loop in `src/main.cpp` and `Simulation::step` in `src/simulation.cpp`.
- Front end and backdoor keys (Section III-C/D, Table V): `src/main.cpp`, `src/demo.hpp`,
  `src/postfx.hpp`, `src/creature_rig.hpp`, `src/audio.cpp`, `cmake/EmbedAssets.cmake`.
- Releases: `.github/workflows/release.yml`; tag `v2026.12.17` points at `88ba47a`.
- Figure colors follow the proposal's diagrams (palette defined in the preamble).
- Test results and cross-toolchain traces on the final code commit `88ba47a` (#55): the full-tier "Build and test" CI run 50108538123
  (70 core tests in each platform job plus the two playthrough tests in their own jobs). Commits after `0ab91af`
  changed only terrain drawing, comments and one pause-menu string.
- Demo video: reference [6] (`https://youtu.be/a-lwO4fRcQg`); the description in Section VII comes from the
  uploaded file `~/Movies/abyss-demo/out/abyss-evolution-demo.mp4` (127.5 s, its `.srt` captions) and
  frames at 0:52, 1:11-1:14 and 1:20-1:44, whose overlay reads grid 2.31-2.52 ms, brute 7.84 ms and
  parallel/8 0.79 ms per tick (mean). These are in-game readings on the author's Mac, not benchmark data.
- The Doxygen API documentation link is in Section I and Section III-E, as L11 requires.
- Sanitizers: the manual runs recorded in `docs/PHASE_7.md` (7E and 7F). Not rerun on the final commit.
- `figures/shot-twilight.jpg` and `shot-leviathan.jpg` are crops of macOS captures of the final build
  (88ba47a, desktop release, `--demo-mode --no-audio --seed=73`, overlay hidden with F3), taken on
  2026-12-18 in the Twilight swarm and Leviathan battle scenes; the full captures are not in the repository.
- `figures/shot-hud.jpg` (Fig. 4) is the author's own in-game screenshot `screenshot007.png` from the
  demonstration recording session on macOS (2026-12-18 01:03, Opening scene, level 1), scaled to
  1512x982. The original is kept outside the repository.

## OWNER checklist before submission

- [ ] Check the course AI policy for the final project, then edit Section IX in your own words
      (marked `% OWNER` in the source). Also decide whether the AI-generated art is acceptable.
- [ ] Confirm every statement in Section IX about what you did yourself (proposal, design decisions,
      macOS playtests, music and art choices).
- [ ] Complete the AI-assistance entries in `docs/REFERENCES.md` for 7E, 7G, the 2026-12-06
      performance re-measurement and this report, and remove its stale "no license yet" line.
- [x] Section VIII says no user study was run. The owner confirmed on 2026-12-18 a complete playthrough
      of the final build on macOS, and Section VIII now says so.
- [x] Confirm the author name and affiliation, and that the repository link (reference [5], handle
      differs from the name) is acceptable and reachable by the grader (owner confirmed 2026-12-18).
- [ ] Verify every number against its source.
- [ ] Read Sections V and VI until you can explain the grid rebuild and query, the thread pool, double
      buffering and central resolution without notes (Q&A).
- [x] Check that Fig. 1 matches the build you submit (retaken from 88ba47a on macOS, 2026-12-18).
- [ ] Optional: rerun the sanitizers on the final commit and update Section VII-A.
