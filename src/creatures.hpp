/**
 * @file creatures.hpp
 * @brief Procedural creature silhouettes, relation rings and species light palette.
 */

#pragma once

#include "abyss/simulation.hpp"
#include "creature_art.hpp"

#include <raylib.h>

namespace abyss {

/// Friendly green used for the player school and positive emphasis.
inline constexpr Color school_light{175, 255, 114, 255};
/// Soft prey-green marking swallowable fish highlights.
inline constexpr Color prey_light{116, 229, 171, 255};
/// Warning yellow/gold around gang-bite targets.
inline constexpr Color swarm_light{255, 213, 112, 255};
/// Danger red: creatures at 160% or more of the school's size (bites land only as rare long shots), and alerts.
inline constexpr Color danger_light{255, 87, 107, 255};

/**
 * @brief Whether a species renders glow organs (lights) of any kind.
 *
 * Non-player only: players draw without built-in lights even though they count
 * every species in the profiles table.
 *
 * @param species Species to query.
 * @return True when its design defines at least one glowing spot.
 */
[[nodiscard]] bool luminous(Species species) noexcept;

/**
 * @brief Draw one creature's procedural silhouette and optional glow organs.
 *
 * Body sway amplitude scales with observed speed; jellyfish, squid and octopus
 * keep body-upright orientations while fish rotate toward facing. Shrimp antennae,
 * puffer spikes, angler lure stalk and Leviathan fins are shape-driven extras;
 * nothing below ~5 px draws detail beyond tinting.
 *
 * @param fish      Agent snapshot providing pose, id-derived phase and velocity.
 * @param time      Session seconds driving shared animation phases.
 * @param tint      Base species colour mixed toward ink internally.
 * @param opacity   Global alpha multiplier in [0, 1] (default fully visible).
 * @param scale     Extra size multiplier on top of body_size (default 1).
 * @param glow_only When true, skips geometry and paints just the light organs.
 * @param shade     Silhouette amount in [0, 1]: 0 keeps the species colours, 1 draws a dark
 *                  body with small dark eyes (deep-water style, docs/ART_DIRECTION.md section 5).
 * @param paint     Traced-art colouring: natural colours, one flat colour (`tint`) or emissive parts only.
 *                  Procedural fallback shapes always use `tint`.
 * @param recolor   Traced art in natural mode: how far colours move toward `tint` [0, 1].
 */
void draw_creature(const Agent& fish, float time, Color tint, float opacity = 1.0F,
                   float scale = 1.0F, bool glow_only = false, float shade = 0.0F,
                   Paint paint = Paint::natural, float recolor = 0.0F);

/**
 * @brief Eye position of a creature's drawn silhouette, used to light danger eyes.
 * @param fish Agent whose current pose places the eye.
 * @return World-space centre of the eye (body centre for eyeless forms).
 */
[[nodiscard]] Vector2 creature_eye(const Agent& fish);

/**
 * @brief Paint food-relation indicator rings around one fish.
 *
 * Swarm targets get four dashed ring arcs, dangerous ones a full ring; hunting
 * predators additionally pulse a red aura. Swallow-level prey stays undecorated.
 *
 * @param fish    Agent whose outline the decorations follow.
 * @param relation Verdict computed for this fish versus the school.
 * @param time    Session seconds pulsing hunting auras.
 * @param opacity Alpha multiplier matching the owning creature pass.
 * @param ring_weight Strength of the ring itself (alpha and thickness); 1 for the menu legend,
 *                    lower in the world so the rings sit under the creature art.
 */
void draw_relation(const Agent& fish, FoodRelation relation, float time, float opacity = 1.0F,
                   float ring_weight = 1.0F);

}  // namespace abyss
