Architecture {#architecture}
============

\htmlonly<p class="ae-eyebrow">How it works</p>\endhtmlonly

The code is split into two layers with a strict one-way dependency:

- The simulation core, `abyss_core`: a static C++20 library with the whole simulation. It does not depend on raylib, a display,
  audio or wall-clock time, so tests and benchmarks build and run without graphics.
- The desktop game, `abyss`. It uses raylib 5.5 for the window, input, drawing and audio, turns mouse and
  keyboard input into commands, and draws the state the core has committed.

\dot
digraph layers {
  graph [bgcolor="transparent", rankdir=TB, nodesep=0.5, ranksep=0.45, fontname="Helvetica"];
  node  [shape=box, style="rounded,filled", fillcolor="#0C1C26", color="#3A606C", fontcolor="#DCE8EC", fontname="Helvetica", fontsize=11, margin="0.2,0.08"];
  edge  [color="#80A2AA", fontcolor="#80A2AA", fontname="Helvetica", fontsize=9, arrowsize=0.7];
  player  [label="Player\nmouse and keyboard", fillcolor="#0E262E"];
  raylib  [label="raylib 5.5\nwindow, input, drawing, audio", color="#9C96D0", fontcolor="#C8C4EC"];
  tests   [label="Tests and benchmarks\nCTest, abyss_playthrough, abyss_benchmark", fillcolor="#0E262E"];
  app     [label="Desktop game: abyss\nmain.cpp, ui.cpp, renderer.cpp, audio.cpp", color="#80E8C4"];
  core    [label="Simulation core: abyss_core\nabyss::Simulation", color="#80E8C4", penwidth=1.6];
  grid    [label="SpatialGrid\ncandidate index"];
  pool    [label="ThreadPool\nparallel creature updates"];
  { rank=same; player; raylib; }
  { rank=same; app; tests; }
  player -> app [label=" input"];
  raylib -> app [dir=both, label=" window, drawing"];
  app -> core [label=" PlayerInput, commands\n world(), events", dir=both];
  tests -> core [label=" public API"];
  core -> grid;
  core -> pool;
}
\enddot

## One frame on the desktop

`main.cpp` runs a classic fixed-timestep loop. Rendering may run at any frame rate, but the simulation always
advances in ticks of exactly 1/60 s:

1. Read focus, mouse, keyboard and window events. Menus and buttons get the click first; the status row at the
   top never captures the mouse.
2. Turn the cursor into a world position through the camera and build a abyss::PlayerInput (target, sprint,
   spread).
3. Add the frame time to an accumulator and call abyss::Simulation::step once per full tick, at most eight
   times per frame. Losing focus pauses the game; open menus and extinction stop the
   accumulator (a level-up does not).
4. Record the events committed by each tick (bites, meals, deaths) for sound and visual feedback, then draw the
   world, the HUD and any menu.

The renderer only reads committed state. Animation uses presentation time, never the simulation's random
number generator, so drawing cannot change the outcome of a run.

## One simulation tick

Every call to abyss::Simulation::step advances the world by one tick in a fixed order:

\dot
digraph tick {
  graph [bgcolor="transparent", rankdir=TB, nodesep=0.3, ranksep=0.32, fontname="Helvetica"];
  node  [shape=box, style="rounded,filled", fillcolor="#0C1C26", color="#3A606C", fontcolor="#DCE8EC", fontname="Helvetica", fontsize=11, width=4.6, margin="0.18,0.07"];
  edge  [color="#80A2AA", arrowsize=0.7];
  input   [label="1  Read PlayerInput: Frenzy and combo timers, sprint stamina, spread;\nkeep the target inside the basin and route it along open water"];
  index   [label="2  Index the current state: grid cells for creatures and food (grid and parallel only)"];
  plan    [label="3  Plan centrally: pack hunts and the school's formation slots"];
  steer   [label="4  Steering and movement for every creature: read current, write own next slot\none loop, or contiguous slices on the thread pool", color="#80E8C4"];
  sync    [label="5  Synchronize: all workers done", shape=box, style="rounded,filled,dashed", fillcolor="#06101A", color="#9C96D0", fontcolor="#9C96D0"];
  combat  [label="6  Bites in attacker order, judged on before/after poses;\none lethal claim per victim, so a fish killed this tick can still bite", color="#EC6052"];
  species [label="7  Species effects: squid ink clouds, puffer inflation"];
  food    [label="8  Plankton and scraps: the closest touching school fish wins each slot (ties: lowest ID)", color="#E8C480"];
  commit  [label="9  Remove the dead, birth one fish if the bar is full and below capacity; swap buffers;\nreplenish wild species, apply levels, update milestones", color="#80E8C4"];
  input -> index -> plan -> steer -> sync -> combat -> species -> food -> commit;
}
\enddot

Step 4 computes only intentions and new positions from a read-only snapshot; decisions that need a view of
several creatures, such as which hunters form a pack, are made before it on the main thread. Everything that
affects more than one creature (bites, who eats which food, births and deaths) is resolved centrally after
the synchronization point, in a fixed order with explicit tie-breaking by stable ID. New creatures join from the
next tick, and nothing keeps a pointer or index across ticks; commands refer to creatures by ID.

## Three interchangeable backends

abyss::Execution selects one of three abyss::Backend values. All three run the same rules and must produce
the same committed state on every tick.

| Backend | Candidate search | Creature updates | Role |
|---|---|---|---|
| `brute` | Every creature, `O(N²)` | Sequential | Reference oracle; default of the core library |
| `grid` | abyss::SpatialGrid cells, then exact checks | Sequential | Default of the desktop game |
| `parallel` | abyss::SpatialGrid cells, then exact checks | abyss::ThreadPool workers | Parallel variant of `grid` |

The playthrough tests run complete games on all three backends and compare Grid and Parallel against Brute
with abyss::Simulation::same_state after every tick. In demo mode, **F4** switches the backend while the game
is running.

### Uniform spatial grid

abyss::SpatialGrid stores only indices into the original arrays. A rebuild counts the elements per cell,
takes prefix sums into an offset table and scatters the indices into one contiguous array, which costs
`O(C + N)` for `C` cells and `N` elements. A query converts a circle into the rectangle of cells it can touch
(rounded outward), and returns an abyss::Candidates view: a borrowed span when the hit is a single column of
cells, or a merged and sorted copy in a scratch buffer when it spans several rows. Sorting keeps candidates in their original order, so
floating-point sums are accumulated in the same order as the brute-force search.

The grid only narrows the candidates; the exact distance, diet and body-capsule checks are the same code in
all backends. When creatures crowd into one cell, the candidate count approaches `N` and the search degrades
back toward quadratic time.

### Thread pool

abyss::ThreadPool (in `src/thread_pool.hpp`) starts between 1 and 64 persistent `std::thread` workers once, not
per tick. Each batch is published under a mutex with a generation counter and a condition variable; workers
take equal contiguous slices of all creatures, the player's school included, read the shared snapshot and
write only their own slots of the next-state array. The calling thread waits until the last worker signals completion, and an exception
thrown by a worker is re-thrown on the calling thread. Workers create no events and use no shared random
number generator; all cross-creature decisions happen afterward on the main thread.

## Determinism and evidence

- The same executable, seed and inputs reproduce the same run tick by tick (replay test).
- The core is compiled without fused multiply-add contraction (`-ffp-contract=off`, or `/fp:precise` on MSVC)
  and uses its own portable trigonometry, so that the four CI toolchains produce identical per-tick traces for
  the two official seeds. This is tested evidence on those toolchains, not a claim of bitwise determinism on
  every platform.
- AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer runs cover the paths the tests execute;
  they are not a proof that no data race exists.

## Performance experiment

The headless `abyss_benchmark` tool compares the backends on fixed inputs. The chart below is the older Phase 4
experiment (synthetic, evenly spread population, 8-vCPU Xeon E5-2660 v2 virtual machine, GCC 11.4, Release) and is
historical. The Phase 7 re-measurement of 2026-12-06 on the same VM and compiler (see
[docs/PERFORMANCE.md](https://github.com/wulukewu/abyss-evolution/blob/main/docs/PERFORMANCE.md), section
"2026-12-06 重測", Traditional Chinese) gives the latest numbers, measured at commit `7ba78ae` before the
long-shot and Leviathan changes: on the official world of about 5,800 fish, sequential
Grid measured about 5.5x faster than Brute and Parallel with 8 workers about 15.8x faster than Brute (2.9x faster
than Grid), as medians of tick time. In the synthetic 5,000-creature case the Phase 7 gains are smaller
(Parallel 8 workers 5.9x over Brute, Grid 1.19x) because Brute itself became much cheaper. These are single-VM,
single-seed results and not a prediction of the game's frame rate.

\htmlonly
<figure class="ae-figure">
  <img src="population-speedup.svg" alt="Speedup of grid and parallel backends over brute force by population size" loading="lazy"/>
  <figcaption>Population vs. speedup, historical Phase 4 synthetic workload. Source data and method:
  <a href="https://github.com/wulukewu/abyss-evolution/blob/main/docs/delivery/PERFORMANCE.md">docs/delivery/PERFORMANCE.md</a> (Traditional Chinese).</figcaption>
</figure>
\endhtmlonly

## Where to read the code

| Area | Files | Start with |
|---|---|---|
| Simulation API and world data | `include/abyss/simulation.hpp`, `src/simulation.cpp` | abyss::Simulation, abyss::World, abyss::Agent |
| Ocean basin: walls, canyon and routing | `include/abyss/basin.hpp`, `src/basin.cpp` | abyss::BasinSpan |
| Backends and profiling | `include/abyss/execution.hpp` | abyss::Execution, abyss::TickProfile |
| Steering and schooling | `src/steering.cpp`, `include/abyss/boids.hpp` | abyss::BoidsForces |
| Spatial search | `include/abyss/spatial_grid.hpp` | abyss::SpatialGrid, abyss::Candidates |
| Collision geometry | `include/abyss/geometry.hpp` | abyss::Pose, abyss::FishGeometry |
| Combat, food and evolution | `src/combat.cpp`, `src/hunting.cpp`, `src/resources.cpp`, `src/evolution.cpp` | abyss::Attack, abyss::EvolutionEffects |
| Thread pool | `src/thread_pool.hpp`, `src/thread_pool.cpp` | abyss::ThreadPool |
| Desktop loop and menus | `src/main.cpp`, `src/ui.hpp`, `src/pause_menu.hpp`, `src/settings.hpp`, `src/demo.hpp` | abyss::DemoRun, abyss::Settings |
| Drawing and effects | `src/renderer.hpp`, `src/terrain.hpp`, `src/creature_art.hpp`, `src/postfx.hpp` | abyss::CreatureArt, abyss::CombatFeedback |
| Audio | `src/audio.hpp` | abyss::GameAudio |
