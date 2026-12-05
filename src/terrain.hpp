/**
 * @file terrain.hpp
 * @brief Presentation of the ocean basin (abyss/basin.hpp): rock walls and seafloor anchored in
 *        world space, plus parallax copies of the same basin as distant canyon layers.
 *
 * The simulation owns the open-water boundary; this module only draws it. The visible rock edge
 * wobbles a few units around the true boundary for a natural outline, so fish confined by the
 * simulation appear to touch the rock rather than stop in mid-water.
 */

#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

namespace abyss {

/// Light around the school used to fade rock rims with distance in dark water.
struct TerrainLight {
    Vec2 center;    ///< World-space centre of the school's light.
    float darkness; ///< 0 in daylight up to 1 in the deepest water.
    float range;    ///< Radius of the lit area in world units.
};

/**
 * @brief Draw distant canyon layers in screen space, behind everything in the world pass.
 *
 * Each layer is the basin outline projected with a parallax factor below one around the view
 * centre, so it moves slower than the camera in both axes and recedes toward the middle of the
 * screen like the far reaches of the same canyon.
 *
 * @param world World whose basin is drawn; nothing is drawn without a basin.
 * @param view World rectangle currently visible.
 * @param size Screen (render target) size in pixels.
 * @return True when the basin layers were drawn (the caller then skips its legacy backdrop).
 */
bool draw_terrain_backdrop(const World& world, Rectangle view, Vector2 size);

/**
 * @brief Draw the near rock walls, the seafloor and the scenery props standing on them, in world
 *        space (call inside BeginMode2D with the world camera).
 * @param world World whose basin is drawn; nothing is drawn without a basin.
 * @param view World rectangle currently visible.
 * @param light School light used to brighten nearby rims.
 * @param time Presentation time in seconds.
 * @return True when the basin rock was drawn (the caller then skips its legacy boundaries).
 */
bool draw_terrain(const World& world, Rectangle view, const TerrainLight& light, float time);

}  // namespace abyss
