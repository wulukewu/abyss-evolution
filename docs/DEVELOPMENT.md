# Development workflow

## Environments

Primary coding-agent workspace: Ubuntu Server VM (suggest Ubuntu 24.04 LTS, 4–8 vCPU, 8–16 GB RAM, 40–60 GB SSD, adjust to host capacity). GPU/desktop not required. Native Apple Silicon macOS workspace: GUI tests and demo. Keep two separate clones, independent build caches and native binaries. GitHub is the source of truth, not rsync of build directories. Prefer dedicated VM or unprivileged user, SSH keys, persistent tmux or existing agent session manager. No secrets in repository. VM needs outbound access to dependencies/GitHub/agent API as appropriate.

Ubuntu prerequisites: `sudo apt update && sudo apt install -y build-essential cmake ninja-build git pkg-config tmux` (actual compiler/CMake suitability verified by agent). Install graphics development dependencies only when building Linux graphical target; use raylib's documented requirements. Optional Xvfb smoke test does not prove gameplay. macOS: Xcode Command Line Tools and `brew install cmake ninja` (if Homebrew installed). Phase 1 pins raylib to a verified release/commit and documents dependency installation. No latest unpinned dependency. Avoid forcing GCC on macOS; native AppleClang normally fine with supported C++20 features.

## Git workflow

main = accepted checkpoints. Agent works on `feature/phase-1-foundation` (later analogous branches); commits and pushes and opens PR. Owner fetches same commit on Mac, tests, reviews, merges. No permanent dev branch necessary initially. Prefer `git pull --ff-only` on main. Review branch via `git fetch origin` and `git switch --detach origin/feature/phase-1-foundation` in clean checkout; use local branch for edits, avoid simultaneous edits on agent branch. Never copy built binaries between OS/architecture. Ensure .gitignore excludes build caches.

## Proposed build contract (not yet implemented)

Phase 1 creates CMakePresets.json with `headless-debug` and `desktop-debug` configure/build/test presets and separate build paths. `ABYSS_BUILD_GAME=OFF` must avoid finding/fetching/linking raylib or GUI libraries. Proposed targets: `abyss_core`, `abyss`, `abyss_tests`, `abyss_benchmark` (benchmark may begin later). Agent may adjust names with docs and explain why. Once verified, `cmake --preset headless-debug`, `cmake --build --preset headless-debug`, `ctest --preset headless-debug --output-on-failure`; same for desktop-debug. Provide a simple native launch command in README; no GUI run claimed in CI unless actually performed. Use GitHub Actions Linux headless and macOS desktop build/tests; pin actions, minimum permissions, no automated merge. Add Linux GUI smoke check only if valuable.

## Performance

Use VM for functional tests and exploratory headless benchmarks. For final numbers use a stable host or reserved VM resources; record CPU, vCPU topology, host contention, compiler, OS, flags, seed, workload and repeat trials. No simultaneous heavy agent builds on the benchmark VM. Linux perf PMU/cache counters may not be available in virtualized environment; verify support and disclose if unavailable. Native Mac measurements can be a separate experiment. Release builds for timing; debug/sanitized builds for correctness. No GPU passthrough or remote rendering infrastructure for this project unless justified later.
