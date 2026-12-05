/**
 * @file basin.hpp
 * @brief Shape of the normal-play ocean: irregular side walls that narrow with depth
 *        into the Leviathan's abyss, and an uneven seafloor.
 *
 * The basin is a fixed layout, not seeded: every run shares it so routes stay
 * comparable. Walls and floor are piecewise-linear tables of fractions of the
 * world size, evaluated with plain float arithmetic only (no transcendental
 * functions), so all toolchains and backends compute identical boundaries.
 * Worlds without a basin (World::basin false, e.g. unit-test arenas) keep the
 * plain rectangle.
 */

#pragma once

#include "abyss/vec2.hpp"

namespace abyss {

struct World;

/// Horizontal extent of open water at one depth, in world units.
struct BasinSpan {
    float left;  ///< Leftmost open-water x at this depth.
    float right; ///< Rightmost open-water x at this depth.
};

/**
 * @brief Open-water span between the side walls at a world y.
 * @param world World whose size (and basin flag) define the walls.
 * @param y World-space depth coordinate; clamped to the world height.
 * @return Wall positions; {0, size.x} when the world has no basin.
 */
[[nodiscard]] BasinSpan basin_span(const World& world, float y) noexcept;

/**
 * @brief Seafloor height under a world x.
 * @param world World whose size (and basin flag) define the floor.
 * @param x World-space horizontal coordinate; clamped to the world width.
 * @return World y of the floor; size.y when the world has no basin.
 */
[[nodiscard]] float basin_floor(const World& world, float x) noexcept;

/**
 * @brief Whether a point is in open water at least `margin` away from walls, floor and the
 *        world rectangle (the surface counts as the rectangle edge).
 * @param world World to test against.
 * @param position Point to test.
 * @param margin Required clearance in world units (0 tests the boundary itself).
 * @return True when the point is inside with the clearance.
 */
[[nodiscard]] bool inside_basin(const World& world, Vec2 position, float margin = 0.0F) noexcept;

/**
 * @brief Move a point to the nearest open water by clamping x between the walls at its depth,
 *        then y above the floor under it, keeping `margin` clearance where the space allows.
 * @param world World to confine to.
 * @param position Point to confine.
 * @param margin Clearance in world units.
 * @return The confined point (unchanged when already inside with the clearance).
 */
[[nodiscard]] Vec2 confine_to_basin(const World& world, Vec2 position, float margin = 0.0F) noexcept;

}  // namespace abyss
