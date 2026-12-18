# Final-commit benchmark on Apple M4 Pro

Standard game world (distribution `normal`, all agents), measured on 2026-12-19 for the final report.

- Code: commit `88ba47a`, built with the `headless-release` preset (`-O3 -DNDEBUG`, plus the project's `-ffp-contract=off`).
- Machine: Apple M4 Pro, 14 cores, macOS 27.0.1, Apple clang 21.0.0 (clang-2100.5.3.3).
- Settings: cell size 128, 30 warm-up ticks, 180 timed ticks, 5 trials, seed 42; workers 1, 2, 4, 8 for `parallel`.
- Command, per setting: `./abyss_benchmark <backend> normal 0 <workers> 128 30 180 5 42`.
- `trials.csv` holds the raw benchmark output; `summary.csv` the median of the five trial means.
- Every trial of every back end ended with the same state digest (`3037165293447889745`).

The machine was in normal desktop use; no core pinning or frequency control was applied.
