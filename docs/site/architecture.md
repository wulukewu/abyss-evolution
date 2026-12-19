Architecture {#architecture}
============

\htmlonly<p class="ae-eyebrow">How it works</p>\endhtmlonly

The code is split into two layers with a strict one-way dependency:

- The simulation core, `abyss_core`: a static C++20 library with the whole simulation. It does not depend on raylib, a display,
  audio or wall-clock time, so tests and benchmarks build and run without graphics.
- The desktop game, `abyss`. It uses raylib 5.5 for the window, input, drawing and audio, turns mouse and
  keyboard input into commands, and draws the state the core has committed.

\htmlonly
<figure class="ae-diagram">
<svg viewBox="0 0 760 412" role="img" aria-label="Layers: the player and raylib feed the desktop game abyss; the game and the tests both use the simulation core abyss_core through its public API; the core owns the SpatialGrid and the ThreadPool. Every dependency points toward the core.">
  <defs>
    <marker id="ae-arrow" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0 0 10 5 0 10z" fill="#80A2AA"/></marker>
  </defs>
  <g class="ae-dg-edge" marker-end="url(#ae-arrow)">
    <line x1="140" y1="82" x2="140" y2="126"/>
    <line x1="400" y1="82" x2="400" y2="126" marker-start="url(#ae-arrow)"/>
    <line x1="262" y1="210" x2="262" y2="264"/>
    <line x1="338" y1="264" x2="338" y2="210"/>
    <line x1="650" y1="210" x2="600" y2="264"/>
    <line x1="270" y1="330" x2="270" y2="356"/>
    <line x1="500" y1="330" x2="500" y2="356"/>
  </g>
  <g class="ae-dg-label">
    <text x="150" y="108">input</text>
    <text x="410" y="108">window, drawing, audio</text>
    <text x="252" y="242" text-anchor="end">PlayerInput, commands</text>
    <text x="348" y="242">world(), events</text>
    <text x="636" y="242">public API</text>
  </g>
  <g class="ae-dg-box"><rect x="40" y="26" width="200" height="56" rx="8"/><text x="140" y="50" class="t">Player</text><text x="140" y="68" class="s">mouse and keyboard</text></g>
  <g class="ae-dg-box ae-dg-violet"><rect x="280" y="26" width="240" height="56" rx="8"/><text x="400" y="50" class="t">raylib 5.5</text><text x="400" y="68" class="s">window, input, drawing, audio</text></g>
  <g class="ae-dg-box ae-dg-band"><rect x="40" y="126" width="480" height="84" rx="10"/>
    <text x="58" y="150" class="t" text-anchor="start">Desktop game <tspan class="c">abyss</tspan></text>
    <g class="ae-dg-chip"><rect x="58" y="164" width="98" height="28" rx="6"/><text x="107" y="183">main.cpp</text>
      <rect x="166" y="164" width="84" height="28" rx="6"/><text x="208" y="183">ui.cpp</text>
      <rect x="260" y="164" width="124" height="28" rx="6"/><text x="322" y="183">renderer.cpp</text>
      <rect x="394" y="164" width="108" height="28" rx="6"/><text x="448" y="183">audio.cpp</text></g></g>
  <g class="ae-dg-box"><rect x="560" y="126" width="180" height="84" rx="10"/><text x="650" y="152" class="t">Tests and benchmarks</text><text x="650" y="172" class="s">CTest, abyss_playthrough,</text><text x="650" y="190" class="s">abyss_benchmark</text></g>
  <g class="ae-dg-box ae-dg-core"><rect x="150" y="264" width="470" height="66" rx="10"/><text x="385" y="292" class="t">Simulation core <tspan class="c">abyss_core</tspan></text><text x="385" y="314" class="s">abyss::Simulation: no raylib, no clock, no display</text></g>
  <g class="ae-dg-box"><rect x="160" y="356" width="220" height="50" rx="8"/><text x="270" y="378" class="t">SpatialGrid</text><text x="270" y="396" class="s">candidate index</text></g>
  <g class="ae-dg-box"><rect x="390" y="356" width="220" height="50" rx="8"/><text x="500" y="378" class="t">ThreadPool</text><text x="500" y="396" class="s">parallel creature updates</text></g>
</svg>
<figcaption>Every dependency points toward the core, so the tests and the benchmark build without a display.</figcaption>
</figure>
\endhtmlonly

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

\htmlonly
<div class="ae-tick" role="list" aria-label="The nine stages of one simulation tick">
  <p class="ae-tick-tag ae-tick-gold">Main thread</p>
  <div class="ae-tick-row" role="listitem"><span>1</span><p><strong>Read PlayerInput.</strong> Frenzy and combo timers, sprint stamina, spread; keep the target inside the basin and route it along open water.</p></div>
  <div class="ae-tick-row" role="listitem"><span>2</span><p><strong>Index the current state.</strong> Grid cells for creatures and food (grid and parallel only).</p></div>
  <div class="ae-tick-row" role="listitem"><span>3</span><p><strong>Plan centrally.</strong> Pack hunts and the school's formation slots.</p></div>
  <p class="ae-tick-tag ae-tick-mint">Workers</p>
  <div class="ae-tick-row ae-tick-work" role="listitem"><span>4</span><p><strong>Steering and movement for every creature.</strong> Read the current state, write only your own next slot: one loop, or contiguous slices on the thread pool.</p></div>
  <div class="ae-tick-row ae-tick-sync" role="listitem"><span>5</span><p><strong>Synchronize.</strong> All workers done.</p></div>
  <p class="ae-tick-tag ae-tick-gold">Main thread, fixed order</p>
  <div class="ae-tick-row ae-tick-ember" role="listitem"><span>6</span><p><strong>Bites in attacker order,</strong> judged on before/after poses; one lethal claim per victim, so a fish killed this tick can still bite.</p></div>
  <div class="ae-tick-row" role="listitem"><span>7</span><p><strong>Species effects.</strong> Squid ink clouds, puffer inflation.</p></div>
  <div class="ae-tick-row" role="listitem"><span>8</span><p><strong>Plankton and scraps.</strong> The closest touching school fish wins each slot (ties: lowest ID).</p></div>
  <div class="ae-tick-row ae-tick-commit" role="listitem"><span>9</span><p><strong>Commit.</strong> Remove the dead, birth one fish if the bar is full and below capacity, swap buffers; replenish wild species, apply levels, update milestones.</p></div>
</div>
\endhtmlonly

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
  <img src="population-speedup.svg" alt="Line chart: speedup over Brute by initial population, 25 to 5,000 creatures; Grid levels off near 5x, Parallel with 8 workers reaches 21.2x at 5,000" loading="lazy"/>
  <figcaption>Speedup over Brute by population, historical Phase 4 synthetic workload (drawn from
  <code>docs/evidence/phase-4/summary.csv</code> by <code>tools/docs/site_speedup_chart.py</code>). Source data and method:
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
