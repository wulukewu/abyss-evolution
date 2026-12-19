Credits and licenses {#credits}
====================

\htmlonly<p class="ae-eyebrow">Production notes</p>\endhtmlonly

Abyss: Evolution is written by Chun-Chen Wu. External libraries provide windowing, drawing, input and audio
only; the simulation, creature behavior, game rules, spatial search, parallel scheduling, event resolution and
benchmarks are the project's own code. The full record, including the exact versions and the role of each
tool, is in [docs/REFERENCES.md](https://github.com/wulukewu/abyss-evolution/blob/main/docs/REFERENCES.md)
(Traditional Chinese).

## References

1. C. W. Reynolds, "Flocks, herds, and schools: A distributed behavioral model," *SIGGRAPH* 1987, pp. 25–34,
   [doi:10.1145/37401.37406](https://doi.org/10.1145/37401.37406). The basis for separation, alignment and
   cohesion in the schooling code; no external Boids source code is used.
2. raylib, <https://github.com/raysan5/raylib>, used for the window, input, drawing and audio.
3. R. Nystrom, "Spatial Partition," *Game Programming Patterns*, 2014,
   <https://gameprogrammingpatterns.com/spatial-partition.html>. The idea behind the uniform grid; the
   contiguous cell layout, candidate ordering and thread pool are implemented in this project.

## Runtime dependencies

| Component | Role | License |
|---|---|---|
| [raylib 5.5](https://github.com/raysan5/raylib/releases/tag/5.5), pinned commit `c1ab645`, with its bundled GLFW 3.4 | Window, input, drawing, audio | zlib/libpng |
| Platform graphics (X.Org and Mesa on Ubuntu; system frameworks on macOS and Windows) | OpenGL and windowing | Per platform |

## Font, music and sound effects

All files are embedded in the executable unmodified. Licenses were checked on 2026-12-03.

| Use | Asset and author | License |
|---|---|---|
| Typeface (game and this site) | [Inter](https://github.com/google/fonts/tree/main/ofl/inter), The Inter Project Authors | SIL OFL 1.1 |
| Sunlight Zone music | [Aquaria](https://opengameart.org/content/aquaria), cynicmusic | CC0 1.0 |
| Twilight Zone music | [Dark Fog](https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1300031), Kevin MacLeod | CC BY 4.0 |
| Midnight Zone music | [Ancient caverns](https://opengameart.org/content/ancient-caverns-horror-ambient-loop), congusbongus | CC0 1.0 |
| Leviathan battle | [Last One Standing (6low)](https://opengameart.org/content/last-one-standing), Centurion_of_war | CC0 1.0 |
| Meal | [bubbles 'pop'](https://opengameart.org/content/bubbles-pop), farfadet46 | CC0 1.0 |
| Fish lost | [Low Thud](https://freesound.org/people/Qvantor/sounds/879272/), Qvantor | CC0 1.0 |
| Level up | [Shine Chime](https://freesound.org/people/Qvantor/sounds/879797/), Qvantor | CC0 1.0 |
| Leviathan warning | [CC0 Deep Monster Roar](https://opengameart.org/content/cc0-deep-monster-roar), trazzz123 | CC0 1.0 |
| Sprint | [bubble bursting](https://freesound.org/people/florianreichelt/sounds/683097/), florianreichelt | CC0 1.0 |
| Birth | [health_restore](https://opengameart.org/content/magic-words-healing-sound-effect), Spring Spring | CC0 1.0 |
| Victory | [Win Jingle](https://opengameart.org/content/win-jingle), Fupi | CC0 1.0 |
| Extinction | [Lose Game Short Music Clip](https://opengameart.org/content/lose-game-short-music-clip), Robin Lamb | CC0 1.0 |

> "Dark Fog" Kevin MacLeod (incompetech.com)
> Licensed under Creative Commons: By Attribution 4.0 License
> <http://creativecommons.org/licenses/by/4.0/>

`abyss --font-license` prints the full font license offline.

The hit-feel sound cues (school and predator bites, Frenzy start and end, the combo scale, level up, and the
Leviathan's charge and hits) are synthesized by the game itself at startup in `src/synth.hpp` (sine sweeps,
decay envelopes, low-pass noise). They contain no external assets.

## Creature and scenery art

The 13 species and 9 scenery props start from images generated with ChatGPT's built-in image generation from
the prompts in `tools/art/CHATGPT_PROMPTS.md`, kept at their full 1254 px size. The project's own offline tools
cut each image into a texture (`tools/art/texture.py`) and trace it into vector shapes (`tools/art/trace.py`,
`tools/art/trace_props.py`); both are embedded in the game. The game draws the textures on meshes that its
own rig bends for swimming, fins and jaws, and uses the vector shapes for rim light, glow and outlines. The
tools use vtracer (MIT or Apache-2.0), mapbox-earcut (ISC), svgelements (MIT), NumPy and SciPy (BSD-3-Clause)
and Pillow (MIT-CMU); none of them ships with the game.

The illustrations on the home page and the title slide of the final presentation are composed from these
same textures by the scripts in `tools/art/deck/` (Pillow and NumPy); they add no outside art.

The app icon (`assets/icon/abyss-icon.svg`) was drawn for this project as a hand-written SVG and is rendered
to its sizes with resvg-py (MIT) and Pillow by `tools/icon/render_icon.py`.

## Build and documentation tools

CMake and CTest (BSD-3-Clause) and Ninja (Apache-2.0) build and test the project. This site is generated by
[Doxygen](https://www.doxygen.nl/) 1.9.8 (GPL-2.0) with [Graphviz](https://graphviz.org/) (EPL-1.0). These tools
are not part of the game.

## AI assistance

AI assistants (in OpenCode, and ChatGPT for reviews) helped implement and test the code, write documentation
and verify builds on Linux. The author chose the design, playtested and accepted each stage. What each tool
did at each stage is recorded in
[docs/REFERENCES.md](https://github.com/wulukewu/abyss-evolution/blob/main/docs/REFERENCES.md).
