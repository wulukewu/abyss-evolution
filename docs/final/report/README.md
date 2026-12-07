# Final report (IEEE)

`abyss-evolution-report.tex` (IEEEtran conference, two columns) and the built
`abyss-evolution-report.pdf`. Current length: **6 pages** (US letter; the last page is partly filled).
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
- Test results and cross-toolchain traces on `6fd4339`: the "Build and test" CI run 47724984324.
- Sanitizers: the manual runs recorded in `docs/PHASE_7.md` (7E and 7F). Not rerun on `6fd4339`.
- `figures/*.jpg` are copies of `docs/site/img/hero.jpg` and `shot-twilight.jpg`.

## OWNER checklist before submission

- [ ] Check the course AI policy for the final project, then edit Section IX in your own words
      (marked `% OWNER` in the source). Also decide whether the AI-generated art is acceptable.
- [ ] Confirm every statement in Section IX about what you did yourself (proposal, design decisions,
      macOS playtests, music and art choices).
- [ ] Add the missing AI-assistance entries to `docs/REFERENCES.md` (7E, 7G, the 2026-12-06
      performance re-measurement, this report) and remove its outdated "no license yet" line.
- [ ] Confirm the author name and affiliation, and that the repository link (reference [5], handle
      differs from the name) is acceptable and reachable by the grader.
- [ ] Verify every number against its source.
- [ ] Read Sections V and VI until you can explain the grid rebuild and query, the thread pool, double
      buffering and central resolution without notes (Q&A).
- [ ] Optional: replace Fig. 1 with fresh captures from the final build, or rerun the sanitizers and
      update Section VII-A.
