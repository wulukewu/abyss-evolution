#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

namespace abyss {

inline constexpr Color school_light{175, 255, 114, 255};
inline constexpr Color prey_light{142, 207, 174, 255};
inline constexpr Color swarm_light{255, 213, 112, 255};
inline constexpr Color danger_light{255, 87, 107, 255};

[[nodiscard]] bool luminous(Species species) noexcept;
void draw_creature(const Agent& fish, float time, Color tint, float opacity = 1.0F,
                   float scale = 1.0F, bool glow_only = false);
void draw_relation(const Agent& fish, FoodRelation relation, float time, float opacity = 1.0F);

}  // namespace abyss
