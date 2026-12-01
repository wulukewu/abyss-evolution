#include "abyss/simulation.hpp"

#include <algorithm>
#include <array>

namespace abyss {
namespace {

constexpr std::array offers{
    std::array{Upgrade::mobility, Upgrade::metabolism, Upgrade::perception},
    std::array{Upgrade::reproduction, Upgrade::defense, Upgrade::depth_adaptation},
};
constexpr std::array upgrades{
    UpgradeInfo{"Mobility", "Pursue or escape: +18% speed, +12% acceleration."},
    UpgradeInfo{"Metabolism", "Travel farther: -28% basic energy use."},
    UpgradeInfo{"Perception", "Forage and evade: +35% follower sensing."},
    UpgradeInfo{"Reproduction", "Grow sooner: breed at 76, spend 30 energy."},
    UpgradeInfo{"Defense", "Fight larger prey: take 25% less bite damage."},
    UpgradeInfo{"Depth adaptation", "Stay deep longer: -55% depth-related energy use."},
};
constexpr EvolutionEffects wild_effects{};

}  // namespace

const UpgradeInfo& upgrade_info(Upgrade upgrade) noexcept {
    return upgrades[static_cast<std::size_t>(upgrade)];
}

std::span<const Upgrade> Simulation::evolution_options() const noexcept {
    if (game_over() || evolution_tier_ >= offers.size() || evolution_points_ < evolution_cost) {
        return {};
    }
    return offers[evolution_tier_];
}

bool Simulation::evolution_complete() const noexcept {
    return evolution_tier_ >= offers.size();
}

void Simulation::earn_evolution(std::size_t points) noexcept {
    const auto remaining = (offers.size() - evolution_tier_) * evolution_cost;
    evolution_points_ += std::min<std::uint64_t>(points, remaining - evolution_points_);
}

bool Simulation::choose_upgrade(Upgrade upgrade) noexcept {
    const auto available = evolution_options();
    if (std::ranges::find(available, upgrade) == available.end()) {
        return false;
    }
    switch (upgrade) {
    case Upgrade::mobility:
        colony_effects_.speed = 1.18F;
        colony_effects_.acceleration = 1.12F;
        break;
    case Upgrade::metabolism: colony_effects_.metabolism = 0.72F; break;
    case Upgrade::perception: colony_effects_.perception = 1.35F; break;
    case Upgrade::reproduction:
        colony_effects_.birth_threshold = 76.0F;
        colony_effects_.birth_cost = 30.0F;
        break;
    case Upgrade::defense: colony_effects_.defense = 0.75F; break;
    case Upgrade::depth_adaptation: colony_effects_.depth_stress = 0.45F; break;
    }
    evolution_points_ -= evolution_cost;
    ++evolution_tier_;
    progress_.record(Milestone::first_evolution);
    return true;
}

const EvolutionEffects& Simulation::effects_for(const Agent& agent) const noexcept {
    return agent.colony == player_colony ? colony_effects_ : wild_effects;
}

}  // namespace abyss
