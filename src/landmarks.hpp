/**
 * @file landmarks.hpp
 * @brief In-world hotspot decorations and the off-screen landmark indicator arrow.
 */

#pragma once

#include "abyss/simulation.hpp"
#include "ui.hpp"

namespace abyss {

/**
 * @brief Draw coral, kelp or vent decorations for every hotspot near the camera view.
 *
 * Sites outside `view` (with margin) are skipped; glow intensity follows each
 * site's richness() so depleted reefs dim until they regrow. Twilight kelps add
 * a boundary ring marking fish concealment areas.
 *
 * @param world Snapshot providing hotspots to decorate.
 * @param view  Camera-space rectangle currently visible.
 * @param time  Session seconds driving gentle motion in the shapes.
 */
void draw_landmarks(const World& world, Rectangle view, float time);

/**
 * @brief Paint the emissive parts of hotspots (vent mouths and their rising bubbles) into the light layer.
 * @param world Snapshot providing hotspots.
 * @param view  Camera-space rectangle currently visible.
 * @param time  Session seconds matching draw_landmarks() motion.
 */
void draw_landmark_glow(const World& world, Rectangle view, float time);

/**
 * @brief Pin an on-edge marker toward the nearest off-screen hotspot with its fill percentage.
 *
 * Only sites fully outside the current view compete; the closest to the school
 * centre is projected onto the viewport border, tinted by richness and labelled
 * "<name> <pct>%". Nothing renders while such a site exists inside view bounds.
 *
 * @param font   Font bundle used for the label text.
 * @param world  Snapshot providing candidate hotspots.
 * @param school Reference point usually at the player school centroid.
 * @param camera Active follow camera mapping world points to screen space.
 * @param view   Visible world rect defining "off-screen".
 * @param size   Canvas extents clamping the pinned label position.
 * @param zones  Interface panels to stay clear of; the marker reserves its own space there.
 */
void draw_landmark_marker(const UiFont& font, const World& world, Vec2 school, Camera2D camera,
                          Rectangle view, Vector2 size, UiZones& zones);

}  // namespace abyss
