#include "abyss/simulation.hpp"

#include <algorithm>

namespace abyss {
namespace {

constexpr std::array sizes{14.0F, 19.0F, 26.0F, 35.0F, 47.0F, 63.0F, 82.0F};
constexpr std::array growth_goals{340.0F, 600.0F, 800.0F, 1200.0F, 1350.0F, 1700.0F};
constexpr std::array upgrades{Upgrade::swift_fins, Upgrade::fertile, Upgrade::glow_eyes,
                             Upgrade::tight_school, Upgrade::burst};
constexpr std::array descriptions{
    UpgradeInfo{"Swift Fins", "Your school swims 12% faster."},
    UpgradeInfo{"Fertile", "Birth costs 20% less satiety."},
    UpgradeInfo{"Glow Eyes", "See farther and find food from farther away."},
    UpgradeInfo{"Tight School", "Bites against larger predators deal 30% more damage."},
    UpgradeInfo{"Burst", "Adds 0.5 seconds of sprint capacity."},
};

}  // namespace

const UpgradeInfo& upgrade_info(Upgrade upgrade) noexcept {
    return descriptions[static_cast<std::size_t>(upgrade)];
}

float Simulation::growth_needed() const noexcept {
    return level_ == max_level ? 0.0F : growth_goals[level_ - 1];
}

FoodRelation Simulation::relation_to(Species species) const noexcept {
    return food_relation(body_size_, species_parameters(species).size);
}

bool Simulation::newly_edible(Species species) const noexcept {
    return level_ > 1 && relation_to(species) == FoodRelation::swallow &&
        food_relation(sizes[level_ - 2], species_parameters(species).size) != FoodRelation::swallow;
}

float Simulation::depth_cost(float depth) const noexcept {
    return 1.0F + std::clamp(depth, 0.0F, 1.0F) * (4.5F / static_cast<float>(level_));
}

void Simulation::eat(AgentId eater, AgentId prey, Vec2 position, float size, float satiety) {
    const float fraction = std::min(1.0F, size / (0.8F * body_size_));
    const float gained = level_ == max_level ? 0.0F : size * fraction * fraction;
    growth_ += gained;
    world_.satiety = std::min(max_satiety, world_.satiety + satiety);
    meals_.push_back({eater, prey, position, satiety, gained});
}

void Simulation::update_evolution() {
    if (game_over() || level_ == max_level || growth_ < growth_needed()) return;
    growth_ -= growth_needed();
    ++level_;
    body_size_ = sizes[level_ - 1];
    for (auto& fish : world_.agents) {
        if (fish.player()) fish.body_size = body_size_;
    }
    if (level_ == max_level) growth_ = 0;
    auto remaining = upgrades;
    for (std::size_t i = 0; i < offer_.size(); ++i) {
        // Sample without replacement with a reproducible bounded draw.
        const auto span = static_cast<std::uint32_t>(remaining.size() - i);
        const auto threshold = (std::uint32_t{0} - span) % span;
        std::uint32_t value;
        do { value = static_cast<std::uint32_t>(random_()); } while (value < threshold);
        std::swap(remaining[i], remaining[i + (value % span)]);
        offer_[i] = remaining[i];
    }
    choosing_ = true;
    progress_.record(Milestone::first_evolution);
}

std::span<const Upgrade> Simulation::evolution_options() const noexcept {
    return choosing_ ? std::span<const Upgrade>(offer_) : std::span<const Upgrade>{};
}

bool Simulation::choose_upgrade(Upgrade upgrade) {
    if (!choosing_ || std::ranges::find(offer_, upgrade) == offer_.end()) return false;
    switch (upgrade) {
        case Upgrade::swift_fins: effects_.speed *= 1.12F; break;
        case Upgrade::fertile: effects_.birth_cost *= 0.8F; break;
        case Upgrade::glow_eyes: effects_.perception *= 1.20F; break;
        case Upgrade::tight_school: effects_.counter_damage *= 1.30F; break;
        case Upgrade::burst: effects_.sprint_capacity += 60; break;
    }
    choosing_ = false;
    update_evolution();
    return true;
}

}  // namespace abyss
