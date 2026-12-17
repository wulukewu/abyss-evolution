<p align="center"><img src="assets/icon/abyss-256.png" width="128" height="128" alt="Abyss: Evolution icon"/></p>

# Abyss: Evolution

A 2D open-world ocean survival game written in C++20: the final project for *Computer Programming and
Application* (程式語言及其應用), Fall 2026 (academic year 115-1), National Central University.

**Project website:** https://wulukewu.github.io/abyss-evolution/ (guide pages and API reference)

**Current status (2026-12-06): Phase 7 is accepted. 7A–7G are merged, followed by the pause, victory and
settings cards (#23), the app icon (#25) and textured art from the full-size originals (#26); the author played
the integrated version on Mac and found it acceptable. A Windows 11 playtest and a current-version performance
re-measurement remain open; see [Current status in the roadmap](docs/ROADMAP.md#目前狀態2026-12-06).**
The [Phase 7 specification and validation record](docs/PHASE_7.md) covers the rules, the headless regressions
and the screenshots. The
desktop game defaults to the sequential uniform grid; brute force and the thread pool can also be selected.
The [performance document](docs/PERFORMANCE.md) has the current Phase 7 re-measurement (2026-12-06; see its section
"目前版本重測") above the historical Phase 4 record, and the [Phase 6 delivery material](docs/delivery/README.md)
is kept as the history of the prototype.

Most project documents under `docs/` (design notes, stage records and test evidence) are written in
Traditional Chinese.

## How to play

- Press **Start game** or **Enter**. In the main menu, **How to play** explains the game in four cards and
  links to the **Species atlas**; **Credits** lists the sources and licenses of all assets. Move the mouse to
  steer the school; **hold left click or Space to sprint**. Once stamina runs out, release both and press
  again to sprint. Sprint bites against yellow-ring prey deal triple damage (four times during Frenzy).
  **Hold right click to spread out, or toggle spread/gather with Tab.** Spreading widens the foraging area but
  draws the attention of hunting packs. The status row at the top never captures the mouse. The first run of
each session fades in short hints at the bottom of the screen, one at a time (moving, eating, sprinting,
growing, new zones and finally the way to the Leviathan); `--no-hints` turns them off, and `--demo-mode`
hides them unless `--hints` is given. `--vector-art` draws the traced flat-colour art instead of the textured
images (a low-end fallback and the baseline for art comparisons). From level 6, an arrow with the distance appears at the screen edge
while the Leviathan is off screen.
- A predator about to lunge shrinks and brightens, and a red dashed line shows where it will strike. Move off
  the line or sprint away; large predators can swallow several fish at once. Kelp forests hide the school but
  slow it down; jellyfish stings paralyze a fish for a moment. A pink-violet light may be an angler's lure,
  squid ink clouds block the view, and deep octopuses hide next to thermal vents.
- Swim through golden plankton, or let your fish's mouths touch prey. Fish at **80% of your size or smaller**
  can be swallowed and flee (pale green, no ring); fish **above 80% and below 160%** must be bitten together
  (yellow ring); fish **160% or larger** are a long shot (red ring): each fish's bite lands only rarely (4% at
  160%, about 1% at 300%), and a landed bite wakes a resting predator, so wearing one down costs many fish.
  The Leviathan takes long shots too, but only eight fish fit on it at once, so before the final level a
  school barely scratches it (about 17 minutes of nonstop biting at level 5) while its lunges cost six fish each.
  A thin bar over a fish your school is biting shows how much health it has left; the Leviathan's bar sits
  under the status strip while it is on screen. A predator chasing you pulses red, and
  dangerous fish approaching from off screen show an arrow at the edge. Your school bites back at predators
  that come close when their size allows. After eating a fish a predator backs off for about three seconds,
  and for the first 12 seconds of a run predators avoid the spawn area.
- Feeding fills the **Next fish** breeding bar. When it is full a new fish is born and the bar empties. The
  school holds 30 fish at level 1 and 10 more per level (90 at level 7); at the cap the bar stays full, and a
  fish is born as soon as a predator opens a slot. The school never
  starves; small food still fills the breeding bar but gives less level growth.
- Eating again within two seconds keeps a **Combo** going; the combo raises growth (up to `1.5` times) and the
  stamina restored by each bite. Fifteen meals in a row trigger **Frenzy**: sprinting is free, bites hit
  harder, and yellow-ring predators avoid you and cannot kill your fish; red-ring predators are still deadly.
  Frenzy lasts five seconds and every fish you swallow adds one more (up to eight seconds left), so steady
  hunting keeps it going; plankton builds the combo but does not extend Frenzy.
  Faint markers at the screen edge point to coral reefs, kelp forests and thermal vents.
- Each level makes the whole school bigger, which changes the food chain, and adds one fixed trait
  automatically: level 2 Faster Swimming, 3 More Fish, 4 Wider View, 5 Sharper Teeth, 6 Longer Frenzy,
  7 Sharper Teeth again. The game does not stop: for about 3.5 seconds a **food chain banner** at the bottom
  shows the new level, the trait and every species whose colour changed (green swallow, gold gang up, red
  danger). The pause menu lists all species in the same three groups. **Goal:** the `20000 × 16000` ocean is a basin whose rock walls close in through the
  Twilight Zone; below the Midnight Zone a winding canyon leads to the Leviathan's abyss. Follow it down and
  defeat the Leviathan together; when you point behind the rock, the school follows open water and slides
  along walls. When it glows, roars and shakes the screen, sprint out of its lunge path; when a
  lunge misses, counterattack. Only eight fish can bite it at once, a bite cuts its rest after a meal short,
  and it takes several lunge cycles to wear down, so a bigger school buys survivors rather than speed. The victory summary shows the time, peak school size, losses, final level,
  kills and traits gained; press **Continue** or **Enter** to keep exploring. After that win the abyss
  slowly refills: a minute later a new Leviathan rises in one of three lairs along the abyss floor, then another
  every minute (and a minute after each one you eat) up to three at once, never right next to your school.
  The run ends when the whole school is gone.
- **M** toggles music and sound effects (kept across restarts). The pause button in the top-left corner
  (hover shows Esc) or **Esc** pauses and resumes; the pause menu can restart the run. After extinction press **R** to restart. **Q** quits; during a run it first asks (**Q** or **Enter** leaves, **Esc** cancels). The window close button quits at once. **F**
  switches full screen, **H** shows collision geometry and **F3** toggles developer information (in demo mode it hides the whole demo overlay instead).

The window can be resized, and **F**, the main menu or the pause settings switch to full screen. The game draws at the native pixel
resolution of the framebuffer and fits the view of the ocean to the aspect ratio; the top row shows the
school, growth, breeding, stamina, depth and the active combo. `--quick-start` skips the main menu and
`--seed=73` sets the world seed. `--backend=brute|grid|parallel` selects the backend; `--workers=1..64`
applies to `parallel` only and defaults to 1 to 8 based on the hardware threads. `--dev-info` starts with
developer information shown and `--no-audio` skips the audio device. Restarting keeps the backend, worker
count and seed; `--help` lists the options.

### Demo mode

Run `./abyss --demo-mode` (Windows PowerShell: `.\abyss.exe --demo-mode`); the screen stays labeled
**DEMO**. Press **F2** to open the scene picker, then click or press **1–6** to load the opening, the
Twilight swarm, about to level up, the Leviathan battle, extinction or the status-effects showcase; F2 or Esc
closes the picker. The same scene with the same `--seed` rebuilds the same starting state.

| Key | Demo use |
|---|---|
| **F1** | Show or hide a panel listing every demo key. |
| **F3** | Hide or show the DEMO bar and the developer overlay together, for clean footage; every demo key keeps working. |
| **F4** | Cycle Brute → Grid → Parallel live. An overlay shows the backend, background worker count, total fish, average and latest tick time, and FPS. |
| **F5** | Fill the growth bar during play: the school levels up at once and the food chain banner shows. |
| **F6** | Add up to five fish; the school holds at most its current capacity (30 at level 1, +10 per level, 90 at level 7). |
| **F7** | Jump to the next zone: Sunlight → Twilight → Midnight → Sunlight. |
| **F8** | Start Frenzy now, as if the school had just eaten 15 meals in a row. |
| **F9** | Refill stamina. |
| **F10** | Fast-forward: 1×, 2× or 4× simulation steps per frame; the demo bar shows the rate above 1×. |
| **F12** | Leave the Leviathan at 1 HP, so the school's next bite wins the game. |

On a Mac keyboard hold **fn** with the F keys (or turn on "Use F1, F2, etc. keys as standard function keys").
F11 is skipped because macOS uses it for Show Desktop.

Demo timing restarts after every switch or scene load. Desktop FPS and tick times are for presentation only;
use `abyss_benchmark` for measurements. These shortcuts do nothing in a normal run.

## Project website and API documentation

The project website is generated by Doxygen and deployed by GitHub Actions (`docs.yml`) after every push to
`main`:

> https://wulukewu.github.io/abyss-evolution/

It has two parts: the English guide pages in `docs/site/` (home, how to play, download and build,
architecture, API guide, credits) and the API reference generated from the English header comments (class
members, UML diagrams, and call and caller graphs, which need Graphviz). The look follows the game's interface
colors (`src/ui_palette.hpp`) and the Inter font; the theme lives in `docs/site/theme/`, and the screenshots
are real captures of the game running under Xvfb on Linux. When you change gameplay, controls or the build,
update the matching guide page too. Pull requests also upload an HTML artifact for preview and print
`build/docs/warnings.log` in the job log, and a strict check (`tools/docs/check_docs.sh`) fails the workflow when a
symbol, parameter or return value is left undocumented. The site theme is written for Doxygen 1.9.8, the version
Ubuntu 24.04 ships and CI uses. To regenerate the same site locally:

```sh
doxygen Doxyfile                       # writes build/docs/html/
cmake --preset headless-debug && cmake --build build/headless-debug --target docs   # the docs target exists only when CMake finds Doxygen
tools/docs/check_docs.sh               # strict pass: fails on undocumented symbols
```

Open `build/docs/html/index.html` in a browser to check the result.

## Download the desktop game

Published builds live on [GitHub Releases](https://github.com/wulukewu/abyss-evolution/releases) and can be
downloaded without a GitHub account; `releases/latest/download/abyss-windows-x64.zip` (and the matching
macOS and Linux filenames) always points at the newest published release. Use Actions artifacts (below)
only for a specific branch or commit.

Sign in to GitHub, open [Actions → Build and test](https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml),
choose a successful run of the branch you want (usually `main`) and scroll to **Artifacts**.

Draft PRs run the fast tier, which already produces every desktop package and compares the traces of four
toolchains. Once a PR is marked ready, the full tier adds the three-backend playthroughs on Windows and macOS.
The full tier must be green before merging; see [CI tiers](docs/DEVELOPMENT.md#ci-分層).

| Platform | Artifact | After unzipping |
|---|---|---|
| Windows x64 | `abyss-windows-x64` | Unzip the inner ZIP and double-click `abyss.exe`. |
| macOS (Intel and Apple Silicon) | `abyss-macos-universal2` | Unzip the inner ZIP and run `./abyss` in that folder. |
| Ubuntu 24.04 x86_64 | `abyss-linux-x86_64` | `tar -xzf abyss-linux-x86_64.tar.gz`, then run `./abyss`. |

Each package includes `HOW_TO_RUN.txt`. The builds are neither signed nor notarized. If the system blocks
them, check where the file came from, then on Windows choose *More info → Run anyway* in SmartScreen; on
macOS right-click the file in Finder and choose *Open*, or run `xattr -d com.apple.quarantine ./abyss` in a
terminal and try again.

## Quick commands (macOS and Linux)

A small `Makefile` wraps the `desktop-release` preset for everyday use; the first run configures the build.

| Command | Does |
|---|---|
| `make` | Build the desktop game |
| `make run` | Build, then play |
| `make demo` | Build, then play in demo mode with the backdoor keys |
| `make test` | Build, then run CTest |

Pass game flags with `ARGS`, for example `make demo ARGS=--no-audio`, and another preset with `PRESET`, for
example `make test PRESET=headless-release` on a machine without a desktop. `make help` lists the targets.
The sections below give the full cmake commands each platform uses.

## Ubuntu: headless build and tests

You need a C++20 compiler, CMake 3.22 or newer and Ninja. After installing the tools, run from the
repository root:

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build git
cmake --preset headless-debug
cmake --build --preset headless-debug
ctest --preset headless-debug --output-on-failure
./build/headless-debug/abyss_tests
```

`headless-debug` sets `ABYSS_BUILD_GAME=OFF`: it neither looks for nor downloads raylib, and needs no
display server, audio or network. CTest runs **67 tests**: 55 functional cases, 1 same-platform replay, 4
optimization cases, 2 official playthroughs (each on all three backends), 4 naive-player survival cases (5
seeds each; the patrol case also checks its total losses over 30 more seeds against a floor derived from `main`) and 1 dodge
regression. The Grid and Parallel playthroughs are compared tick by tick with a Brute
run of the same seed, so the full large-world regressions take a while.

```sh
cmake --preset headless-release
cmake --build --preset headless-release
ctest --preset headless-release --output-on-failure
./build/headless-release/abyss_playthrough
./build/headless-release/abyss_playthrough 73 parallel 4
```

## Apple Silicon macOS: native build and playtest

Check out the commit to verify in a clean working tree and run these in a **native arm64** terminal of a
logged-in desktop session. The first time, run `xcode-select --install` and `brew install cmake ninja`.

```sh
test "$(uname -m)" = arm64
git rev-parse HEAD
cmake --preset desktop-release
cmake --build --preset desktop-release --parallel 4
lipo -info build/desktop-release/abyss | grep -F 'x86_64 arm64'
ctest --preset desktop-release --no-tests=error --output-on-failure
./build/desktop-release/abyss
```

Expect CTest 67/67. The author has played 7B, 7C, the Fun pass and the 7G terrain. The HiDPI changes still need a check on a
Retina display: text and fish outlines, window resizing and switching to and from full screen. Please also
click the menus and move the mouse over the top status row to confirm the school keeps steering.

## Windows x64: native build and playtest

Install Visual Studio 2022 or Build Tools 2022 with the **Desktop development with C++** workload (MSVC v143
x64 tools and a Windows SDK), and CMake 3.22 or newer. From PowerShell at the repository root:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release --parallel 4
ctest --preset windows-release --output-on-failure
.\build\windows-release\Release\abyss.exe
```

Expect CTest 67/67. The game is a GUI program; to read the output of `--help` or `--font-license`, wait for
it and redirect it in PowerShell, for example:

```powershell
Start-Process .\build\windows-release\Release\abyss.exe -ArgumentList '--help' -Wait -RedirectStandardOutput help.txt
Get-Content help.txt
```

A Windows 11 playtest is still pending: click the menus at 100% and 150% display scaling, confirm the school
follows the mouse, switch to and from full screen, and test the audio.

## Ubuntu: optional desktop build

The desktop game uses X11. Install the development packages, then use the same build and test commands as on
macOS:

```sh
sudo apt install libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
cmake --preset desktop-debug
cmake --build --preset desktop-debug
ctest --preset desktop-debug --output-on-failure
./build/desktop-debug/abyss
```

Running the window needs an X11 session with OpenGL; on a server without graphics use the headless build. On
all three platforms the desktop build downloads a pinned raylib version the first time it is configured;
after building, the game runs without a network connection.
For presentations use `desktop-release`, which has configure, build and test presets too. Fonts and audio are
embedded in the executable, so there are no runtime data files to copy; the earlier release-candidate
process is kept in the [Phase 6 record](docs/delivery/RELEASE_CANDIDATE.md).

## Project layout and documents

- `include/abyss/` and `src/{simulation,steering,boids,ocean,basin,geometry,combat,resources,evolution,progress,state,thread_pool}.cpp`:
  the standalone simulation core `abyss_core`.
- `src/{main,renderer,creatures,landmarks,terrain,ui,feedback,audio,guide}.cpp` (hit feel comes from the header
  `hit_feel.hpp` and synthesized sound effects from `synth.hpp`): the desktop program `abyss`, which handles
  the raylib window, input, camera, time accumulation, event feedback, onboarding hints, procedural drawing
  and audio.
- `docs/site/`: the English guide pages and theme of the project website.
- `tests/simulation_test.cpp`: 54 functional cases and 1 same-platform replay. `tests/synth_test.cpp`: checks
  the synthesized sound clips. `tests/playthrough.cpp`: two
  official three-backend playthrough routes, four naive-player strategies and the dodge test.
  `tests/optimization_test.cpp`: grid, equivalence, worker-pool and mid-run backend-switch tests.
  `tests/linux_gui.sh`: real mouse feeding, pause, quit, predator encounters and UI pass-through on Linux;
  `tests/linux_demo.sh`: demo-mode scenes, shortcuts and backend switching.
- `benchmarks/`: the [Phase 7B official-start stress test](docs/PHASE_7.md#7b-驗證紀錄); the
  [performance document](docs/PERFORMANCE.md) holds the current re-measurement (Phase 7, 2026-12-06) and, separately, the historical Phase 4 record of the older rules.
- [Submitted proposal](docs/proposal.pdf) · [Gameplay improvements](docs/PHASE_5.md) · [Design](docs/DESIGN.md) ·
  [Roadmap](docs/ROADMAP.md) · [Development workflow](docs/DEVELOPMENT.md) ·
  [Dependencies and references](docs/REFERENCES.md) · [Art direction](docs/ART_DIRECTION.md) · [AGENTS.md](AGENTS.md)

The full early design discussion is in the [project notes](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)
(may require access to a private repository).
