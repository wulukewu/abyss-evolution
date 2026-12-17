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

/**
 * @brief Where a school heading from one point to another should aim inside the basin.
 *
 * Returns `to` when it lies in the rock (the caller confines it, so the school gathers along the
 * wall) or when the straight path stays in open water; otherwise a waypoint midway between
 * the walls one depth gap nearer the target's depth, at most 900 units (exactly 600 when the gap is under 300),
 * so a school led toward a point behind the rock follows the canyon instead of pressing on it.
 *
 * @param world World whose basin is used; without a basin `to` is returned unchanged.
 * @param from Current position (the school centre).
 * @param to Desired destination (the cursor target).
 * @return The destination or an intermediate waypoint in open water.
 */
[[nodiscard]] Vec2 basin_waypoint(const World& world, Vec2 from, Vec2 to) noexcept;

/**
 * @brief Centre of open water at a depth: the Leviathan's lair at its preferred depth.
 * @param world World whose basin is used; without a basin this is the horizontal middle.
 * @param depth Depth fraction of the lair.
 * @return World-space point midway between the walls at that depth.
 */
[[nodiscard]] Vec2 basin_lair(const World& world, float depth) noexcept;

/**
 * @brief Share of a depth band's full-width rectangle that is open water.
 *
 * Normal play scales each band's plankton and wildlife counts by this share so the basin shape
 * keeps the rectangle's ecological density instead of crowding the narrower deep water.
 *
 * @param world World whose basin is measured.
 * @param top Depth fraction where the band begins.
 * @param bottom Depth fraction where the band ends.
 * @return Fraction in (0, 1]; exactly 1 when the world has no basin.
 */
[[nodiscard]] float basin_open_fraction(const World& world, float top, float bottom) noexcept;

}  // namespace abyss
