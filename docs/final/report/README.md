# Final report (IEEE)

`abyss-evolution-report.tex` (IEEEtran conference, two columns) and the built
`abyss-evolution-report.pdf`. Current length: **6 pages** (US letter).
Course requirement: 4-8 pages.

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
- Performance (Tables V-VI, Fig. 4): `docs/evidence/phase-7-perf/summary.csv`; the sequential-stage
  times and candidate counts come from the profile rows of `trials.csv` beside it.
- Test results and cross-toolchain traces on the final code commit `88ba47a` (#55): the full-tier "Build and test" CI run 50108538123
  (70 core tests in each platform job plus the two playthrough tests in their own jobs). Commits after `0ab91af`
  changed only terrain drawing, comments and one pause-menu string.
- Demo video: reference [6] (`https://youtu.be/a-lwO4fRcQg`). The Doxygen API documentation link is in Section III, as L11 requires.
- Sanitizers: the manual runs recorded in `docs/PHASE_7.md` (7E and 7F). Not rerun on the final commit.
- `figures/shot-twilight.jpg` and `shot-leviathan.jpg` are crops of macOS captures of the final build
  (88ba47a, desktop release, `--demo-mode --no-audio --seed=73`, overlay hidden with F3), taken on
  2026-12-18 in the Twilight swarm and Leviathan battle scenes; the full captures are not in the repository.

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
