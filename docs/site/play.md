How to play {#play}
===========

\htmlonly<p class="ae-eyebrow">Field guide</p>\endhtmlonly

Press **Start game** or **Enter** on the title screen. **How to play** in the main menu shows the same rules
in four cards, the **Species atlas** lists every creature by zone, and **Credits** lists the music, sound and
font licenses.

The first run of each session fades in short hints at the bottom of the screen, one at a time: moving,
eating, sprinting away from predators, growing, diving deeper and finally the way to the Leviathan. Each hint
leaves early once you do what it describes.

\htmlonly
<figure class="ae-shot">
  <img src="shot-howto.jpg" alt="The in-game How to play screen with four rule cards" width="1280" height="720"/>
</figure>
\endhtmlonly

## Goal

The ocean is a continuous `20000 × 16000` basin: open water spans the whole width at the surface, the rock walls
close in through the Twilight Zone, and deep in the Midnight Zone a winding canyon leads down to the Leviathan's
abyss. Dive from the Sunlight Zone through the Twilight Zone, follow the canyon to the bottom, and defeat the
**Leviathan** together with your school. If you point at a spot behind the rock, the school follows the open
water toward it and slides along walls instead of pressing on them. When it glows, roars and
shakes the screen, sprint out of its lunge path; when a lunge misses, it is open to a counterattack.

Winning shows a two-column card: the result and buttons on the left, and your school with its numbers
(size, level, body size, kills, losses, peak school, time and traits gained) on the right. Press
**Continue** or **Enter** to keep exploring. The run ends only when the whole school is gone.

The Leviathan is a long fight. Your bites on it are long shots, and only eight of them can land in one tick,
so before the final level a school barely scratches it, and a bigger school buys survivors rather than speed. After your victory the abyss
slowly refills: a minute later a new Leviathan rises at one of three lairs along the abyss floor, then another
every minute (and a minute after each one you eat), up to three at once, never right next to your school.

## Settings

The pause menu has a **Settings** page: master, music and sound-effect volume, mute, brightness (70–130%),
screen shake, onboarding hints and fullscreen. Changes are saved automatically and loaded at the next start;
a missing or damaged file falls back to the defaults. Command-line flags such as `--no-audio` or `--no-hints`
only override the current run.

| System | Settings file |
|---|---|
| macOS | `~/Library/Application Support/AbyssEvolution/settings.ini` |
| Linux | `$XDG_CONFIG_HOME/abyss-evolution/settings.ini` (or `~/.config/abyss-evolution/settings.ini`) |
| Windows | `%APPDATA%\AbyssEvolution\settings.ini` |

## Controls

| Input | Action |
|---|---|
| Move the mouse | Steer the school. The status row at the top of the screen never captures the mouse. |
| Hold **left click** or **Space** | Sprint. Once stamina runs out, release both and press again to sprint. |
| Hold **right click**, or toggle with **Tab** | Spread out. A wider school finds more food but draws the attention of hunting packs. |
| **Esc** or the pause button (top left) | Pause or resume. The pause menu shows the run (school, stats, traits, food chain, next goal) and the settings; **Tab** switches page. |
| **R** | Restart: at once after extinction; from the pause menu and the victory card after a confirmation. |
| **M** | Mute or unmute music and sound effects (kept across restarts). |
| **Q** | Quit. During a run (playing, paused or after victory) it asks first: **Q** or **Enter** leaves, **Esc** goes back. |
| Window close button | Quit at once. |
| **F** | Switch between full screen and a window (also in the main menu and the pause settings). |
| **H** / **F3** | Show collision geometry / toggle developer information (in demo mode **F3** hides the demo overlay instead). |

The window can be resized, and **F**, the main menu or the pause settings switch to full screen. The game renders at the native
pixel resolution of the framebuffer and widens or narrows the view of the ocean to match the aspect ratio.

## Read the food chain

Size decides what your school can eat. Each creature is marked relative to the size of your fish:

\htmlonly
<div class="ae-legend">
  <div class="ae-mint"><strong>Swallow</strong><span>80% of your size or smaller. Prey flees; swim through it. Pale green, no ring.</span></div>
  <div class="ae-gold"><strong>Gang up</strong><span>Between 80% and 160%. Bite it together; sprint bites deal triple damage. Yellow ring.</span></div>
  <div class="ae-ember"><strong>Flee</strong><span>160% or larger. It can eat your fish, and your bites rarely land: about 4% per bite at 160%, 1% at 300%. A bite that lands wakes a resting predator. Red ring.</span></div>
</div>
\endhtmlonly

- Golden plankton is food for everyone: swim through it.
- A thin health bar appears over a creature your school is biting and fades a few seconds later. While a
  Leviathan is on screen, its bar sits under the status row.
- A predator that is chasing you pulses red. Dangerous fish approaching from off screen show an arrow at the
  edge of the view.
- Before a lunge, a predator shrinks and brightens, and a red dashed line shows where it will strike. Move off
  the line or sprint away. Large predators can swallow several fish at once.
- Your school bites back at predators that come close, if their size allows it. After eating a fish, a predator
  backs off for about three seconds, and for the first 12 seconds of a run predators avoid the spawn area.
- Kelp forests hide the school but slow it down. Jellyfish stings paralyze a fish for a moment. A pink-violet
  light in the dark may be an angler's lure, squid ink clouds block your view, and deep octopuses hide next to
  thermal vents. Faint markers at the screen edge point to coral reefs, kelp forests and vents.

## Grow, breed and evolve

\htmlonly
<div class="ae-grid-2">
  <div class="ae-panel">
    <p class="ae-eyebrow">Next fish</p>
    <p>Every meal fills the breeding bar. When it is full, a new fish is born and the bar empties. The school
    can hold 30 fish at level 1 and 10 more with every level (90 at level 7). At the cap the bar stays full, and a new fish is born as soon as a predator opens a slot. The school never
    starves; small food still fills the breeding bar but gives less level growth.</p>
  </div>
  <div class="ae-panel">
    <p class="ae-eyebrow">Combo and Frenzy</p>
    <p>Eating again within two seconds keeps a combo going. The combo raises growth (up to 1.5 times) and the
    stamina each bite restores. Fifteen meals in a row trigger <strong>Frenzy</strong>: sprinting is free,
    bites hit harder (four times with a sprint bite), and yellow-ring predators avoid you and cannot kill
    your fish. Red-ring predators are still deadly. Frenzy lasts five seconds, and every fish you swallow adds
    one more (up to eight seconds left at a time), so steady hunting keeps it going; plankton builds the
    combo but does not extend Frenzy.</p>
  </div>
</div>
\endhtmlonly

## Levels and the food chain

Each level makes the whole school bigger, so the food chain shifts in your favour. The game never stops to
level up. A **food chain banner** at the bottom of the screen shows for about 3.5 seconds with the new level,
the trait gained and every species whose colour changed: green (swallow), gold (gang up) or red (danger). The
pause menu lists all species in the same three groups.

Each level adds one fixed trait automatically:

| Level | Trait | What it helps with | Effect |
|---|---|---|---|
| 2 | Faster Swimming | Escape lunges and chase down prey | Speed +12% |
| 3 | More Fish | New fish are born sooner | Breeding bar fills 25% faster |
| 4 | Wider View | See farther; more light in the deep | View +20% |
| 5 | Sharper Teeth | Gang up on big fish and the Leviathan | Bites on bigger fish +30% |
| 6 | Longer Frenzy | More Frenzy time, more stamina | Frenzy +1.5 s, meals restore 25% more stamina |
| 7 | Sharper Teeth | Stacks with level 5 | Bites on bigger fish +30% again |

From level 6, an arrow with the distance points toward the Leviathan whenever it is off screen.

## The three zones

\htmlonly
<div class="ae-zones">
  <figure><img src="zone-sunlight.jpg" alt="Illustration of the Sunlight Zone" loading="lazy"/><figcaption><strong>Sunlight Zone</strong>Feed and grow your school.</figcaption></figure>
  <figure><img src="zone-twilight.jpg" alt="Illustration of the Twilight Zone" loading="lazy"/><figcaption><strong>Twilight Zone</strong>Larger prey live deeper.</figcaption></figure>
  <figure><img src="zone-midnight.jpg" alt="Illustration of the Midnight Zone" loading="lazy"/><figcaption><strong>Midnight Zone</strong>Find the Leviathan near the seafloor.</figcaption></figure>
</div>
\endhtmlonly

| Zone | Species |
|---|---|
| Sunlight | Sunlight shoal, Shrimp, Puffer, Shallow hunter |
| Twilight | Lanternfish, Jellyfish, Squid, Barracuda |
| Midnight | Angler, Gulper eel, Deep octopus, Leviathan |

## Command-line options

| Option | Effect |
|---|---|
| `--quick-start` | Skip the title menu. |
| `--seed=N` | Generate the world from a specific seed, for example `--seed=73`. |
| `--backend=brute\|grid\|parallel` | Pick the simulation backend (default `grid`). See \ref architecture. |
| `--workers=1..64` | Worker threads for `parallel`; by default 1 to 8, based on the hardware. |
| `--dev-info` | Start with developer information shown. |
| `--no-audio` | Do not open an audio device. |
| `--no-hints` | Turn off the first-run hints. |
| `--hints` | Show the hints even in demo mode, where they are hidden by default. |
| `--vector-art` | Draw the traced flat-colour art instead of the textured images (a fallback for slow machines). |
| `--demo-mode` | Enable the presentation shortcuts below. |
| `--help` | Print all options. |
| `--font-license` | Print the embedded font license and exit. |

Restarting a run keeps the backend, worker count and seed.

## Demo mode

Demo mode is for presentations and quick testing. Start it with `./abyss --demo-mode` (Windows:
`.\abyss.exe --demo-mode`), or `make demo` on macOS and Linux. The screen is labeled **DEMO** (**F3** can hide it), the
first-run hints stay off unless you add `--hints`, and the keys below become available. None of them do
anything in a normal run.

### Scenes and presentation

These keys work anywhere in demo mode, including the menus.

| Key | Effect |
|---|---|
| **F2** | Open the scene picker. Click a scene or press a number from **1** to **6**: Opening, Twilight swarm, About to evolve, Leviathan battle, Extinction, Status effects. **F2** or **Esc** closes it. |
| **F3** | Hide or show the whole demo overlay (the DEMO bar and the developer panel) for clean footage. Every demo key keeps working while it is hidden. Outside demo mode, **F3** toggles the developer information instead. |
| **F4** | Cycle the backend live: Grid, Parallel, Brute. The overlay shows the backend, worker count, total fish, average and latest tick time, and FPS. |

### Shortcuts during play

These keys work while a run is in progress (not in a menu or after extinction).

| Key | Effect |
|---|---|
| **F1** | Show or hide a panel that lists every demo key. |
| **F5** | Fill the growth bar: the school levels up at once and the food chain banner shows. |
| **F6** | Add up to five fish, up to the current school capacity (30 at level 1, 10 more per level). |
| **F7** | Jump to the next zone: Sunlight, Twilight, Midnight, then back to Sunlight. |
| **F8** | Start Frenzy now, as if the school had just eaten 15 meals in a row; an active Frenzy is topped back up. |
| **F9** | Refill sprint stamina. |
| **F10** | Fast-forward: run the simulation at 1×, 2× or 4× speed. The DEMO bar shows the rate above 1×. |
| **F12** | Leave a living Leviathan at 1 HP, so the school's next bite on it wins the game. |

On a Mac keyboard hold **fn** with the F keys, or turn on *Use F1, F2, etc. keys as standard function keys*
in the keyboard settings. **F11** is not used because macOS reserves it for Show Desktop.

The same scene with the same `--seed` always rebuilds the same starting state. Timing in the overlay restarts
after every backend switch or scene load. Desktop FPS and tick times are for presentation only; measurements
use the headless `abyss_benchmark` tool.
