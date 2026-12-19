# Final report (IEEE)

`abyss-evolution-report.tex` (IEEEtran conference, two columns) and the built
`abyss-evolution-report.pdf`. Current length: **8 full pages** (US letter, the same paper size as the
submitted proposal). Course requirement: 6-8 pages (L11 p.9, which replaces the 4-8 pages of the L1
syllabus). Page 8 is full, so any addition pushes the references onto a ninth page.

The structure follows the final slides: the game (Section II), the flowchart (III), the key functions
(IV), namespaces, classes and ownership (V), and the experiments (VI). The three back ends are called
Brute force, Grid and Parallel throughout. The author asked to leave out commit hashes, commands and the
proposal comparison table.

## Course requirements (L11 p.9) and where they are

| Requirement | Where |
|---|---|
| Abstract, Introduction | Abstract, Section I |
| Flowchart | Section III, Fig. 4 (one frame) and Fig. 5 (one step) |
| Namespace, class, key functions | Section IV (one subsection per key function, Listings 1-2, Fig. 6), Section V (Fig. 7, Table V) |
| Experiments with a YouTube link | Section VI (link in VI-A and in Section I) |
| GitHub link | Section I list and reference [5] |
| Doxygen link | Section I list and Section V-E |
| .exe folder (optional) | Section V-E: release packages, including `abyss.exe` |
| Backdoor keys (L11 p.7) | Section V-D (one paragraph) |
| Libraries and other people's work cited | Section I (raylib), Acknowledgment (assets, credits page), Section VIII (AI) |

## Figures

All diagrams are TikZ or pgfplots in `figures/*.tex`, drawn in the dark palette of the game and the
final slides (colors `ab*` in the preamble, sampled from the slides). Their lettering uses Inter, the
game's own typeface, through `\abfont`; the body text stays in Times as IEEEtran requires.

| Fig. | File | Source |
|---|---|---|
| 1 | `foodchain.tex` | thresholds from `food_relation` in `src/combat.cpp`; sizes from `species_table`; sprites `sprite-*.png` |
| 2 | `species.tex` | sprites `sprite-*.png`, trimmed copies of `assets/art/textures/*.png`; sizes from `species_table` |
| 3 | `shot-twilight.jpg`, `shot-leviathan.jpg` | captures of the final desktop release in demonstration mode (overlay hidden), 2026-12-19, Twilight swarm and Leviathan battle scenes |
| 4 | `flowchart.tex` | the frame loop in `src/main.cpp` and `Simulation::step` |
| 5 | `tick.tex` | `Simulation::step` |
| 6 | `gridquery.tex` | schematic: 46 fixed points, one query |
| 7 | `architecture.tex` | `CMakeLists.txt`, `include/abyss/simulation.hpp` |
| 8 | `artflow.tex` with `art-*.png` | `assets/art/source/leviathan.png` (1); renders of `tools/art/art_sheet.cpp`: `pairs` vector side (2, drawn on a wider canvas so the tail is not clipped), `overlay` (3), `anim` swim and jaw frames (4, 5) |
| 9 | `shot-hud.jpg` | the author's own screenshot `screenshot007.png` (Retina, 3024x1964), scaled to 2268x1473 |
| 10 | `scaling.tex` | `docs/evidence/phase-7-perf/summary.csv` (VM) and `docs/evidence/final-m4/summary.csv` (laptop) |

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
- Species (Table III): `species_table` in `src/ocean.cpp`; behaviors from `src/steering.cpp`,
  `src/combat.cpp` and `src/hunting.cpp`. Trait names and effects: `src/evolution.cpp`, as shown on screen
  by `trait_text` in `src/ui.cpp`.
- Decision chain (Table IV): `Simulation::move_agent` in `src/steering.cpp`.
- VM performance (Tables I, VII-IX, Fig. 10): `docs/evidence/phase-7-perf/summary.csv`, measured on an
  earlier commit; the stage times of Table VIII come from the profile (sixth, diagnostic) rows of
  `trials.csv` beside it, divided by the 180 timed ticks. For Parallel the stage-4 time is `dispatch_ns`.
- Laptop performance (Tables I and VII, Fig. 10): `docs/evidence/final-m4/`, measured on the final code on
  the author's Apple M4 Pro on 2026-12-19; every trial ended with the same state digest.
- Front end and backdoor keys (Sections V-C, V-D): `src/main.cpp`, `src/demo.hpp`, `src/postfx.hpp`,
  `src/creature_rig.hpp`, `src/audio.cpp`, `cmake/EmbedAssets.cmake`, `docs/site/credits.md`.
- Releases: `.github/workflows/release.yml`.
- Test results and cross-toolchain traces on the final code: the full-tier "Build and test" CI run
  50108538123.
- Demo video: reference [6]; the description in Section VI-A comes from
  `~/Movies/abyss-demo/out/abyss-evolution-demo.mp4` and its `.srt` captions. The overlay readings are
  in-game values on the author's Mac, not benchmark data.

## OWNER checklist before submission

- [x] Section VIII rewritten to the author's wording (2026-12-19): AI models named, no tool names.
- [ ] Verify every number against its source.
- [ ] Read Section IV until you can explain the grid rebuild and query, the thread pool, double
      buffering and central resolution without notes (Q&A).
