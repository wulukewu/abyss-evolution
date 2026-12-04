/**
 * @file geometry.hpp
 * @brief Fish body shapes and mouth-contact predicates shared by combat, foraging and drawing.
 */

#pragma once

#include "abyss/vec2.hpp"

namespace abyss {

/**
 * @brief Placement of one fish used as the input to every geometric test.
 *
 * `facing` is expected to be a unit vector; degenerate values fall back to
 * +x inside fish_geometry().
 */
struct Pose {
    Vec2 position;  ///< Center of the body in world units.
    Vec2 facing;    ///< Direction the fish points; normalized internally before use.
    float size;     ///< Body scale factor that drives all derived radii (world units).
};

/**
 * @brief Capsule-and-mouth approximation of a fish body.
 *
 * The body is the segment from `back` to `front` inflated by `body_radius`;
 * bites are detected through the small circle at `mouth` with `mouth_radius`.
 */
struct FishGeometry {
    Vec2 back;         ///< Tail end of the body capsule (behind the center).
    Vec2 front;        ///< Nose end of the body capsule.
    Vec2 mouth;        ///< Center of the mouth circle, slightly ahead of the nose.
    float body_radius; ///< Radius of the collision capsule around the body segment.
    float mouth_radius;///< Radius of the mouth circle used for bite tests.
};

/// Fraction of pose.size measured forward from the center where the nose tip sits.
inline constexpr float body_front_fraction = 0.57F;
/// Collision-capsule radius as a fraction of pose.size.
inline constexpr float body_radius_fraction = 0.58F;
/// Combined reach bound (front offset plus radius) bounding where contact can happen.
inline constexpr float body_extent_fraction = body_front_fraction + body_radius_fraction;

/**
 * @brief Derive the capsule and mouth geometry of a fish from its pose.
 *
 * Normalizes facing first; a zero or non-finite facing falls back to `{1, 0}`.
 *
 * @param pose Placement of the fish.
 * @return Geometry whose numbers are fractions of the pose size per the constants above.
 */
[[nodiscard]] FishGeometry fish_geometry(Pose pose) noexcept;

/**
 * @brief Squared distance from a point to the body capsule of a fish.
 *
 * Callers compare against squared radii so no square root is taken here.
 *
 * @param point World-space query point.
 * @param body  Geometry previously produced by fish_geometry().
 * @return Squared perpendicular distance; zero when the point lies on the capsule axis.
 */
[[nodiscard]] double body_distance_squared(Vec2 point, const FishGeometry& body) noexcept;

/**
 * @brief Static overlap test between an attacker's mouth circle and a victim's body capsule.
 *
 * Both poses are compared after translating the attacker relative to the victim,
 * so this answers "would the mouth touch the body right now?" using only current positions.
 *
 * @param attacker Attacker placement.
 * @param victim   Victim placement.
 * @return True when the mouth circle reaches the victim capsule (distance within the summed radii).
 */
[[nodiscard]] bool mouth_overlaps(Pose attacker, Pose victim) noexcept;

/**
 * @brief Swept contact test across one tick of motion for both predator and prey.
 *
 * Mouth travel and prey rotation are interpolated in up to eight slices; each
 * slice checks whether the moving mouth segment grazes the rotating prey capsule,
 * and the exact start/end poses are always tested too because midpoints alone do not cover them.
 *
 * @param from     Predator pose at the start of the tick.
 * @param to       Predator pose at the end of the tick.
 * @param prey_from Prey pose at the start of the tick.
 * @param prey_to   Prey pose at the end of the tick.
 * @return True when any sampled configuration makes mouth-to-body contact.
 */
[[nodiscard]] bool mouth_contact(Pose from, Pose to, Pose prey_from, Pose prey_to) noexcept;

}  // namespace abyss
