<p align="center">
  <img src="docs/site/img/social-preview.png" alt="Abyss: Evolution — lead a school of fish from the sunlit shallows down to the Leviathan's abyss" width="100%"/>
</p>

<p align="center">
  <a href="https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml"><img src="https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml/badge.svg?branch=main" alt="Build and test"/></a>
  <a href="https://github.com/wulukewu/abyss-evolution/actions/workflows/docs.yml"><img src="https://github.com/wulukewu/abyss-evolution/actions/workflows/docs.yml/badge.svg?branch=main" alt="Docs"/></a>
  <a href="https://github.com/wulukewu/abyss-evolution/releases/latest"><img src="https://img.shields.io/github/v/release/wulukewu/abyss-evolution?label=release&color=2fb898" alt="Latest release"/></a>
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white" alt="C++20"/>
  <img src="https://img.shields.io/badge/raylib-5.5-1f1f1f" alt="raylib 5.5"/>
  <img src="https://img.shields.io/badge/platforms-Windows%20%7C%20macOS%20%7C%20Linux-5a6b7b" alt="Windows, macOS and Linux"/>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-9c96d0" alt="MIT license"/></a>
</p>

<p align="center">
  <a href="https://github.com/wulukewu/abyss-evolution/releases/latest"><b>Download</b></a> ·
  <a href="https://wulukewu.github.io/abyss-evolution/"><b>Website</b></a> ·
  <a href="https://wulukewu.github.io/abyss-evolution/play.html">How to play</a> ·
  <a href="https://wulukewu.github.io/abyss-evolution/architecture.html">Architecture</a> ·
  <a href="https://wulukewu.github.io/abyss-evolution/api.html">API reference (Doxygen)</a> ·
  <a href="docs/ROADMAP.md">Roadmap</a>
</p>

**Abyss: Evolution** is a 2D open-world ocean survival game written from scratch in C++20. You steer the
leader of a school of fish with the mouse; the rest of the school follows on its own, forages, gangs up on
prey too big for one fish and scatters from predators. Eat to breed and evolve, dive from the Sunlight Zone
through a narrowing basin to the abyss, and defeat the Leviathan together.

Under the game sits a deterministic simulation core with **three interchangeable backends** (brute force, a
uniform spatial grid and a thread pool), each checked tick by tick against the sequential brute-force
reference. It is the final project for *Computer Programming and Application* (程式語言及其應用), Fall 2026
(academic year 115-1), National Central University, Taiwan.

<table>
  <tr>
    <td width="50%"><img src="docs/site/img/hero.jpg" alt="Illustration: a small school of fish swims above the Leviathan in the abyss"/></td>
    <td width="50%"><img src="docs/site/img/zone-twilight.jpg" alt="Illustration: a barracuda winds up a dashed strike line at the school in the Twilight Zone"/></td>
  </tr>
  <tr>
    <td align="center"><sub>Facing the Leviathan in the abyss</sub></td>
    <td align="center"><sub>A dashed line telegraphs a predator's lunge</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/site/img/zone-sunlight.jpg" alt="Illustration: the school heads for food in the Sunlight Zone"/></td>
    <td width="50%"><img src="docs/site/img/zone-midnight.jpg" alt="Illustration: the school between a gulper eel and an angler in the Midnight Zone"/></td>
  </tr>
  <tr>
    <td align="center"><sub>Sunlight Zone</sub></td>
    <td align="center"><sub>Midnight Zone</sub></td>
  </tr>
</table>

<sub>Illustrations composed from the game's own textures (<code>tools/art/deck/</code>), not screenshots.</sub>

<table>
  <tr>
    <td align="center"><h3>3</h3>depth zones</td>
    <td align="center"><h3>12</h3>species</td>
    <td align="center"><h3>90</h3>fish in a fully grown school</td>
    <td align="center"><h3>~6,000</h3>creatures in the official world</td>
    <td align="center"><h3>3</h3>simulation backends</td>
    <td align="center"><h3>72</h3>CTest cases</td>
  </tr>
</table>

## Contents

- [Quick start](#quick-start)
- [How to play](#how-to-play)
- [Demo mode](#demo-mode)
- [How it works](#how-it-works)
- [API reference (Doxygen)](#api-reference-doxygen)
- [Building from source](#building-from-source)
- [Tests and CI](#tests-and-ci)
- [Repository layout](#repository-layout)
- [Documentation map](#documentation-map)
- [Project status](#project-status)
- [Credits and license](#credits-and-license)

## Quick start

### Play a published build

Grab the newest package from [GitHub Releases](https://github.com/wulukewu/abyss-evolution/releases/latest);
no GitHub account is needed and the links below always point at the latest published release.

| Platform | Download | Run |
|---|---|---|
| Windows x64 | [`abyss-windows-x64.zip`](https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-windows-x64.zip) | Unzip and double-click `abyss.exe` |
| macOS (Intel and Apple Silicon) | [`abyss-macos-universal2.zip`](https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-macos-universal2.zip) | Unzip and run `./abyss` in that folder |
| Ubuntu 24.04 x86_64 | [`abyss-linux-x86_64.tar.gz`](https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-linux-x86_64.tar.gz) | `tar -xzf abyss-linux-x86_64.tar.gz && ./abyss` |

Each release lists `SHA256SUMS.txt`, and each package includes `HOW_TO_RUN.txt`. Fonts, art and audio are
embedded in the executable, so there is nothing else to copy.

> [!NOTE]
> The builds are neither signed nor notarized. If the system blocks them, check where the file came from,
> then on Windows choose *More info → Run anyway* in SmartScreen; on macOS right-click the file in Finder and
> choose *Open*, or run `xattr -d com.apple.quarantine ./abyss` and try again.

<details>
<summary>Need a build of a specific branch or commit?</summary>

Sign in to GitHub, open [Actions → Build and test](https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml),
choose a successful run of that branch and download `abyss-windows-x64`, `abyss-macos-universal2` or
`abyss-linux-x86_64` under **Artifacts**. Each artifact wraps the same package as a release (unzip the inner
archive first).

</details>

### Build and play from source (macOS and Linux)

You need a C++20 compiler, CMake 3.22+ and Ninja; the first configure downloads a pinned raylib.

```sh
git clone https://github.com/wulukewu/abyss-evolution.git
cd abyss-evolution
make run        # build the desktop game (desktop-release preset), then play
```

On Ubuntu, install the X11 and OpenGL development packages first (see [Ubuntu — desktop game](#building-from-source)).

| Command | Does |
|---|---|
| `make` | Build the desktop game |
| `make run` | Build, then play |
| `make demo` | Build, then play in [demo mode](#demo-mode) |
| `make test` | Build, then run CTest |
| `make help` | List the targets |

Pass game flags with `ARGS` (`make demo ARGS=--no-audio`) and another preset with `PRESET`
(`make test PRESET=headless-release` on a machine without a desktop). Windows and the full per-platform
commands are under [Building from source](#building-from-source).

## How to play

Press **Start game** or **Enter**. The main menu also has **How to play** (four illustrated cards), the
**Species atlas** and **Credits**. The full guide lives on the website:
[How to play](https://wulukewu.github.io/abyss-evolution/play.html).

### Controls

| Input | Action |
|---|---|
| Mouse | Steer the school (the top status row never captures the mouse) |
| Hold **left click** or **Space** | Sprint (uses stamina; once it runs out, release and press again) |
| Hold **right click**, or toggle with **Tab** | Spread out to forage wider (but hunting packs notice) |
| **Esc** or the top-left button | Pause and resume; the pause menu can restart the run |
| **M** | Toggle music and sound effects (kept across restarts) |
| **F** | Toggle full screen |
| **R** | Restart after extinction |
| **Q** | Quit (during a run it asks first: **Q**/**Enter** leaves, **Esc** cancels) |
| **H** / **F3** | Show collision geometry / developer information |

### The food chain at a glance

Prey is colored by its size relative to your fish, and the colors change every time your school levels up.

| Ring | Size vs. your fish | What happens |
|---|---|---|
| ![swallow](https://img.shields.io/badge/pale_green-no_ring-a8e6c0) | ≤ 80% | Swallow it whole; it flees from you |
| ![gang up](https://img.shields.io/badge/yellow-ring-e8c480) | 80% – 160% | Bite it together as a school; sprint bites deal triple damage |
| ![danger](https://img.shields.io/badge/red-ring-ec6052) | ≥ 160% | A long shot: each bite lands rarely (4% at 160%, ~1% at 300%) and wakes a resting predator |

A predator about to lunge shrinks and brightens while a **red dashed line** shows where it will strike: move
off the line or sprint away. Large predators can swallow several fish at once.

### Growing the school

<table>
  <tr>
    <td valign="top" width="50%">

**Breeding and combos**

- Feeding fills the **Next fish** bar; when full, a fish is born.
- The school holds 30 fish at level 1 and 10 more per level (90 at level 7).
- Eating again within two seconds keeps a **Combo** going: up to 1.5× growth and more stamina per bite.
- 15 meals in a row trigger **Frenzy**: free sprinting, harder bites, and yellow-ring predators can't kill
  your fish. Each fish swallowed extends it (up to eight seconds left).

  </td>
    <td valign="top" width="50%">

**Evolution traits (one per level)**

| Level | Trait |
|:---:|---|
| 2 | Faster Swimming |
| 3 | More Fish |
| 4 | Wider View |
| 5 | Sharper Teeth |
| 6 | Longer Frenzy |
| 7 | Sharper Teeth again |

  </td>
  </tr>
</table>

### The world and the goal

The `20000 × 16000` ocean is a basin whose rock walls close in through the Twilight Zone; deep in the
Midnight Zone a winding canyon leads to the Leviathan's abyss. Kelp hides the school but slows it, jellyfish stings
paralyze, an angler's pink-violet lure is a trap, squid ink blocks the view and octopuses hide by thermal
vents. Faint edge markers point to reefs, kelp forests and vents; from level 6 an arrow points to the
Leviathan.

When the Leviathan glows, roars and shakes the screen, sprint out of its lunge path, then counterattack when
it misses. Only eight fish can bite it at once, so a bigger school buys survivors rather than speed. After the
victory summary you can keep exploring, and new Leviathans slowly rise again (up to three at once). The run
ends when the whole school is gone.

<details>
<summary>Command-line options</summary>

| Flag | Effect |
|---|---|
| `--quick-start` | Skip the main menu |
| `--seed=73` | Set the world seed |
| `--backend=brute\|grid\|parallel` | Choose the simulation backend (default: `grid`) |
| `--workers=1..64` | Worker threads for `parallel` (default: 1–8 from the hardware threads) |
| `--demo-mode` | Start in [demo mode](#demo-mode) |
| `--dev-info` | Start with developer information shown |
| `--no-hints` / `--hints` | Turn the first-run hints off / force them on in demo mode |
| `--vector-art` | Draw the traced flat-colour art instead of textures (low-end fallback) |
| `--no-audio` | Skip the audio device |
| `--help` | List every option |

Restarting keeps the backend, worker count and seed. On Windows the game is a GUI program; to read `--help`,
redirect its output:
`Start-Process .\abyss.exe -ArgumentList '--help' -Wait -RedirectStandardOutput help.txt`.

</details>

## Demo mode

Run `./abyss --demo-mode` (or `make demo`); the screen is labeled **DEMO** (**F3** hides the label for clean
footage). Press **F2** to open the scene picker and choose **1–6**: Opening, Twilight swarm, About to evolve,
Leviathan battle, Extinction or Status effects. The same scene with the same `--seed` rebuilds the same state.

| Key | Demo use |
|:---:|---|
| **F1** | Show or hide a panel listing every demo key |
| **F2** | Scene picker |
| **F3** | Hide or show the DEMO bar and developer overlay together, for clean footage |
| **F4** | Cycle Brute → Grid → Parallel live, with backend, workers, fish count, tick time and FPS |
| **F5** | Fill the growth bar: level up now and show the food-chain banner |
| **F6** | Add up to five fish (within the current capacity) |
| **F7** | Jump to the next zone: Sunlight → Twilight → Midnight → Sunlight |
| **F8** | Start Frenzy now |
| **F9** | Refill stamina |
| **F10** | Fast-forward: 1×, 2× or 4× simulation steps per frame |
| **F12** | Leave the Leviathan at 1 HP |

> [!TIP]
> On a Mac keyboard hold **fn** with the F keys (or turn on "Use F1, F2, etc. keys as standard function
> keys"). F11 is skipped because macOS uses it for Show Desktop. Demo FPS and tick times are for
> presentation only; use `abyss_benchmark` for measurements.

## How it works

The code is split into two layers with a strict one-way dependency. The simulation core knows nothing about
raylib, the display, audio or wall-clock time, so tests and benchmarks build and run without graphics.

```mermaid
flowchart TB
    player(["Player<br/>mouse and keyboard"])
    raylib["raylib 5.5<br/>window · input · drawing · audio"]
    app["<b>Desktop game: abyss</b><br/>main.cpp · ui.cpp · renderer.cpp · audio.cpp"]
    tests["Tests and benchmarks<br/>CTest · abyss_playthrough · abyss_benchmark"]
    core["<b>Simulation core: abyss_core</b><br/>abyss::Simulation"]
    grid["SpatialGrid<br/>uniform-grid broad phase"]
    pool["ThreadPool<br/>parallel creature updates"]

    player -- input --> app
    raylib <--> app
    app -- "PlayerInput, commands" --> core
    core -- "world(), events" --> app
    tests -- public API --> core
    core --> grid
    core --> pool
```

- **Fixed timestep.** The desktop loop renders at any frame rate but advances the simulation in ticks of
  exactly 1/60 s (at most eight per frame). The renderer only reads committed state, and animation never
  touches the simulation's RNG, so drawing cannot change the outcome of a run.
- **One tick, in a fixed order.** Read input → index the grid → plan pack hunts and formation centrally →
  steer and move every creature from a read-only snapshot (one loop, or contiguous slices on the thread pool)
  → synchronize → resolve bites, food and births centrally with stable-ID tie-breaking → swap buffers.
- **Three backends, one answer.** `brute` is the sequential O(n²) oracle, `grid` the default sequential
  uniform grid built with a counting sort, and `parallel` the grid plus a reusable worker pool. Backends can
  be switched mid-run, and the playthrough tests compare all three tick by tick.

On the official ~6,000-creature world (8-vCPU Xeon VM, GCC 11, median of five Release trials) one tick took
**46.1 ms** with brute force, **8.3 ms** with the grid and **2.9 ms** with the grid on 8 workers. The machine
was not idle; see [PERFORMANCE.md](docs/PERFORMANCE.md) for the protocol, the small-world cases where brute
force wins and the caveats.

Read more: [Architecture guide](https://wulukewu.github.io/abyss-evolution/architecture.html) ·
[Design document](docs/DESIGN.md) (Chinese)

## API reference (Doxygen)

The [project website](https://wulukewu.github.io/abyss-evolution/) is generated by Doxygen and redeployed by
GitHub Actions after every push to `main`. Besides the English guide pages it carries a full API reference
built from the header comments, with UML-style collaboration diagrams and call/caller graphs.

<table>
  <tr>
    <td><a href="https://wulukewu.github.io/abyss-evolution/api.html"><b>API guide</b></a><br/><sub>Map of every header and its key types</sub></td>
    <td><a href="https://wulukewu.github.io/abyss-evolution/annotated.html"><b>Classes</b></a><br/><sub>Every class, struct and union</sub></td>
    <td><a href="https://wulukewu.github.io/abyss-evolution/files.html"><b>Files</b></a><br/><sub>Headers and sources with graphs</sub></td>
    <td><a href="https://wulukewu.github.io/abyss-evolution/namespaceabyss.html"><b>Namespace <code>abyss</code></b></a><br/><sub>Free functions, enums and constants</sub></td>
  </tr>
</table>

Good places to start reading:

| Type | Header | Role |
|---|---|---|
| [`abyss::Simulation`](https://wulukewu.github.io/abyss-evolution/classabyss_1_1Simulation.html) | `include/abyss/simulation.hpp` | Owns the world and advances it with `step()` |
| [`abyss::World`](https://wulukewu.github.io/abyss-evolution/structabyss_1_1World.html) | `include/abyss/simulation.hpp` | The committed state the game draws and the tests inspect |
| [`abyss::Agent`](https://wulukewu.github.io/abyss-evolution/structabyss_1_1Agent.html) | `include/abyss/simulation.hpp` | One creature: pose, species, state machine |
| [`abyss::PlayerInput`](https://wulukewu.github.io/abyss-evolution/structabyss_1_1PlayerInput.html) | `include/abyss/simulation.hpp` | Target, sprint and spread for one tick |
| [`abyss::Execution`](https://wulukewu.github.io/abyss-evolution/structabyss_1_1Execution.html) | `include/abyss/execution.hpp` | Backend selection and worker count |
| [`abyss::SpatialGrid`](https://wulukewu.github.io/abyss-evolution/classabyss_1_1SpatialGrid.html) | `include/abyss/spatial_grid.hpp` | Uniform-grid neighbor candidates |
| [`abyss::ThreadPool`](https://wulukewu.github.io/abyss-evolution/classabyss_1_1ThreadPool.html) | `src/thread_pool.hpp` | Reusable workers for the parallel backend |

<details>
<summary>Regenerate the site locally</summary>

The theme targets Doxygen 1.9.8 (the Ubuntu 24.04 version CI uses); Graphviz is needed for the diagrams.

```sh
doxygen Doxyfile              # writes build/docs/html/index.html
tools/docs/check_docs.sh      # strict pass: fails on any undocumented symbol, @param or @return
```

The CMake `docs` target does the same when CMake finds Doxygen. Guide pages live in `docs/site/`, the theme
in `docs/site/theme/` (colors follow `src/ui_palette.hpp`). Pull requests upload the HTML as an artifact for
preview, and the `check-docs` job fails when a public symbol is left undocumented.

</details>

## Building from source

`abyss_core` and the tests build anywhere with a C++20 compiler and CMake 3.22+. The desktop game downloads a
pinned raylib the first time it is configured; after that it builds and runs offline.

| Preset | Builds | Typical use |
|---|---|---|
| `headless-debug` / `headless-release` | Core, tests, benchmarks (no raylib, no display) | CI, servers, quick test runs |
| `desktop-debug` / `desktop-release` | Everything plus the game | Playing and presentations |
| `windows-release` | Everything plus the game (MSVC) | Windows |

<details>
<summary><b>Ubuntu — headless build and tests</b></summary>

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build git
cmake --preset headless-release
cmake --build --preset headless-release
ctest --preset headless-release --output-on-failure
./build/headless-release/abyss_playthrough 20261130 all 4   # official route on all three backends
./build/headless-release/abyss_playthrough 73 parallel 4      # seed 73, parallel backend, 4 workers
```

`headless-*` sets `ABYSS_BUILD_GAME=OFF`: it needs no raylib, display, audio or network. The full
large-world playthroughs take a while.

</details>

<details>
<summary><b>Ubuntu — desktop game</b></summary>

The desktop game uses X11 and OpenGL.

```sh
sudo apt install libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
cmake --preset desktop-release
cmake --build --preset desktop-release
ctest --preset desktop-release --output-on-failure
./build/desktop-release/abyss
```

</details>

<details>
<summary><b>macOS (Apple Silicon or Intel)</b></summary>

Once: `xcode-select --install` and `brew install cmake ninja`. Then, in a native terminal of a logged-in
desktop session:

```sh
cmake --preset desktop-release
cmake --build --preset desktop-release --parallel 4
ctest --preset desktop-release --no-tests=error --output-on-failure
./build/desktop-release/abyss
```

</details>

<details>
<summary><b>Windows x64</b></summary>

Install Visual Studio 2022 or Build Tools 2022 with the **Desktop development with C++** workload (MSVC v143
x64 and a Windows SDK) and CMake 3.22+. From PowerShell at the repository root:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release --parallel 4
ctest --preset windows-release --output-on-failure
.\build\windows-release\Release\abyss.exe
```

</details>

## Tests and CI

`ctest` runs **72 tests**, all seeded and deterministic:

| Group | Count | What it checks |
|---|---:|---|
| Simulation cases (`tests/simulation_test.cpp`) | 58 | Movement, Boids, combat, food chain, predators, Frenzy, evolution, basin, Leviathan and more |
| Same-platform replay | 1 | The same seed reproduces the same world |
| Optimization (`tests/optimization_test.cpp`) | 4 | Grid correctness, backend equivalence, worker pool, mid-run backend switch |
| Official playthroughs (`tests/playthrough.cpp`) | 2 | Two full routes to victory, each on all three backends, compared tick by tick with Brute |
| Naive-player survival | 4 | Still, circle, patrol and dive strategies over several seeds |
| Lunge evasion | 1 | Dodging a telegraphed lunge works |
| Synth clips, settings file | 2 | Synthesized sound effects and the saved settings |

`tests/linux_gui.sh` and `tests/linux_demo.sh` additionally drive the real game under Xvfb on Linux.

| Workflow | Runs on | Does |
|---|---|---|
| [Build and test](.github/workflows/build.yml) | Pull requests and pushes to `main` that touch the build | Linux headless CTest (sharded), Windows/macOS/Linux desktop packages and smoke tests, and a trace comparison across four toolchains (glibc, musl, macOS, MSVC). Ready PRs add the full desktop playthroughs. |
| [Docs](.github/workflows/docs.yml) | Every pull request and push to `main` | Builds the Doxygen site, runs the strict `check-docs` pass, deploys to GitHub Pages from `main` |
| [Release](.github/workflows/release.yml) | Manual dispatch | Builds the three packages and opens a draft release `vYYYY.MM.DD[.N]` with `SHA256SUMS.txt` |

Changes that only touch Markdown, `docs/**` or `LICENSE` skip the build workflow. The full tier must be green
before merging; see [CI tiers](docs/DEVELOPMENT.md#ci-分層).

## Repository layout

```text
abyss-evolution/
├── include/abyss/      Public headers of the simulation core (abyss_core)
├── src/                Core implementation, plus the raylib desktop game
│                       (main, renderer, creatures, terrain, ui, audio, demo, guide, ...)
├── tests/              CTest suites, playthrough routes and Linux GUI scripts
├── benchmarks/         abyss_benchmark and the scripts that run and chart the suite
├── assets/             Embedded art, audio, fonts and the app icon (licenses in Credits)
├── cmake/              Asset embedding and the Windows manifest
├── tools/              Art pipeline, basin generator, icon renderer, docs checker
├── docs/
│   ├── site/           English guide pages and theme of the Doxygen website
│   ├── delivery/       Phase 6 course-delivery snapshot (prototype history)
│   ├── evidence/       Screenshots, traces and measurements behind each stage
│   └── *.md            Design, roadmap, development and stage records
├── Doxyfile            Website and API reference configuration
├── CMakePresets.json   headless-*, desktop-* and windows-release presets
└── Makefile            make / run / demo / test shortcuts
```

Simulation code in `include/abyss/` and the core sources must stay independent of raylib; the game only
turns input into commands and draws committed state.

## Documentation map

The README and website are in English; most documents under `docs/` are written in Traditional Chinese.

| Document | Language | What's inside |
|---|:---:|---|
| [Website guide pages](https://wulukewu.github.io/abyss-evolution/) | EN | How to play, download and build, architecture, API guide, credits |
| [Submitted proposal](docs/proposal.pdf) | EN | The authoritative course scope |
| [DESIGN.md](docs/DESIGN.md) | ZH | Game and simulation design in depth |
| [ROADMAP.md](docs/ROADMAP.md) | ZH | Stages, acceptance gates and current status |
| [DEVELOPMENT.md](docs/DEVELOPMENT.md) | ZH | Workflow, branches, CI tiers |
| [PERFORMANCE.md](docs/PERFORMANCE.md) | ZH | Benchmark protocol and results |
| [PHASE_7.md](docs/PHASE_7.md) · [PHASE_5.md](docs/PHASE_5.md) | ZH | Gameplay specifications and validation records |
| [ART_DIRECTION.md](docs/ART_DIRECTION.md) | ZH | Art direction and its implementation log |
| [REFERENCES.md](docs/REFERENCES.md) | ZH | Dependencies, papers and asset licenses |
| [delivery/](docs/delivery/README.md) | ZH | Phase 6 prototype delivery material |
| [AGENTS.md](AGENTS.md) | EN | Rules for AI coding agents working in this repository |

> [!IMPORTANT]
> **Contributing or using an AI agent here?** Read [AGENTS.md](AGENTS.md) first. In short: one acceptance
> gate per branch and draft PR, keep the core free of raylib, keep brute force as the oracle, and document
> every public API with English Doxygen comments (`tools/docs/check_docs.sh` must pass).

## Project status

Phase 7 (gameplay redesign) and the parallel art track are **accepted**: the author played the integrated
build on Mac and found it acceptable. Later work added long-shot bites, health bars and a tougher, returning
Leviathan (#50), plus the demo backdoor keys and `make` shortcuts (#51). Open items:

- [ ] Windows 11 playtest (menus at 100% and 150% scaling, mouse steering, full screen, audio)
- [ ] Intel Mac playtest of the universal2 build
- [ ] Final course deliverables: review the drafts in [`docs/final/`](docs/final/) (slides, IEEE report, demo script) and record the demo

The authoritative, dated status is kept in [ROADMAP.md](docs/ROADMAP.md#目前狀態2026-12-06).

## Credits and license

The game builds on [raylib](https://www.raylib.com/) 5.5, the [Inter](https://rsms.me/inter/) font (OFL) and
openly licensed music and sound effects; every asset, paper and library with its license is listed on the
[Credits page](https://wulukewu.github.io/abyss-evolution/credits.html) and in
[REFERENCES.md](docs/REFERENCES.md), which also record how AI tools were used.

Code is released under the [MIT License](LICENSE) © 2026 wulukewu. Third-party assets keep their own licenses.
