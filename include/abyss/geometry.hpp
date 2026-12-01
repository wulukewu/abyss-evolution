#pragma once

#include "abyss/vec2.hpp"

namespace abyss {

struct Pose {
    Vec2 position;
    Vec2 facing;
    float size;
};

struct FishGeometry {
    Vec2 back;
    Vec2 front;
    Vec2 mouth;
    float body_radius;
    float mouth_radius;
};

inline constexpr float body_front_fraction = 0.57F;
inline constexpr float body_radius_fraction = 0.58F;
inline constexpr float body_extent_fraction = body_front_fraction + body_radius_fraction;

[[nodiscard]] FishGeometry fish_geometry(Pose pose) noexcept;
[[nodiscard]] double body_distance_squared(Vec2 point, const FishGeometry& body) noexcept;
[[nodiscard]] bool mouth_overlaps(Pose attacker, Pose victim) noexcept;
[[nodiscard]] bool mouth_contact(Pose from, Pose to, Pose prey_from, Pose prey_to) noexcept;

}  // namespace abyss
