#pragma once

#include "abyss/simulation.hpp"

namespace abyss {

struct Steering {
    Vec2 acceleration;
    Behavior behavior;
};

[[nodiscard]] bool can_prey_on(const Agent& predator, const Agent& prey, float colony_defense) noexcept;
[[nodiscard]] Vec2 player_steering(const Agent& player, Vec2 target, float speed_limit) noexcept;
[[nodiscard]] Steering autonomous_steering(const World& world, const Agent& agent, const Agent& leader,
                                           const EvolutionEffects& colony_effects, bool regroup,
                                           std::vector<std::size_t>& neighbors);

}  // namespace abyss
