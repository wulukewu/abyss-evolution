#pragma once

#include "abyss/simulation.hpp"

namespace abyss {

struct Steering {
    Vec2 acceleration;
    Behavior behavior;
    AgentId bite_target = 0;
    Vec2 look{};
    std::uint32_t retreat_ticks = 0;
    std::optional<FoodTarget> food_target = std::nullopt;
};

[[nodiscard]] Vec2 player_steering(const Agent& player, Vec2 target, float speed_limit) noexcept;
[[nodiscard]] Steering autonomous_steering(const World& world, const Agent& agent, const Agent& leader,
                                           const EvolutionEffects& colony_effects, bool regroup, const Agent* ordered,
                                           std::span<const unsigned> reservations, std::vector<std::size_t>& neighbors,
                                           TickProfile* profile);

}  // namespace abyss
