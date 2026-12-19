# Illustrations composed from the game's textures

These scripts compose the title and zone illustrations of the final presentation (2026-12-18) and of the
documentation site. They are not screenshots: every creature, prop and colour comes from
`assets/art/textures/` and follows the renderer's rules (food is a gold diamond; mint, gold and ember top
edges mean swallow, gang up and flee; windup dashes show a strike heading). No outside art is added.

| Script | Output | Shows |
|---|---|---|
| `compose.py` | 2560x1440 title art (site `hero.jpg`) | Leviathan at the right, a small school above it, sun shafts |
| `compose_zones.py` | 1472x1048 Sunlight and Twilight tiles | School heading for food past a shoal and a puffer; a barracuda winding up a strike line beside a jellyfish |
| `compose_midnight.py` | 2280x933 Midnight tile, or 1491x933 with `site` | School between a gulper eel and an angler by a vent |
| `artlib.py` | | Shared canvas helpers for `compose_zones.py` |

`render_site.sh` writes the site's `docs/site/img/hero.jpg` and `zone-{sunlight,twilight,midnight}.jpg`:
it trims the Sunlight and Twilight tiles to 16:10 and uses the 16:10 Midnight layout. Each script is
deterministic (fixed random seeds); resolution is the `SCALE` constant at its top. Requires Python 3 with
Pillow and NumPy.

    tools/art/deck/render_site.sh
    python3 tools/art/deck/compose.py assets/art/textures cover.jpg
