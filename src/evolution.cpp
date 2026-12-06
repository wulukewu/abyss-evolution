#include "abyss/simulation.hpp"

#include <algorithm>
#include <limits>

namespace abyss {
namespace {

constexpr std::array sizes{14.0F, 19.0F, 26.0F, 35.0F, 47.0F, 63.0F, 82.0F};
// Levels 3-7 need 1.5x the former growth: the larger school (capacity grows with level), Frenzy
// sustained by hunting and the funnel toward the abyss all speed play up; the first two levels
// keep the accepted opening.
constexpr std::array growth_goals{260.0F, 1300.0F, 2700.0F, 3525.0F, 3600.0F, 5175.0F};
constexpr std::array upgrades{Upgrade::swift_fins, Upgrade::fertile, Upgrade::glow_eyes,
                             Upgrade::tight_school, Upgrade::burst};
constexpr std::array descriptions{
    UpgradeInfo{"Swift Fins", "Your school swims 12% faster."},
    UpgradeInfo{"Fertile", "Fill the breeding bar 25% faster."},
    UpgradeInfo{"Glow Eyes", "See farther and find food from farther away."},
    UpgradeInfo{"Tight School", "Bites against larger predators deal 30% more damage."},
    UpgradeInfo{"Burst", "Frenzy lasts 1.5 seconds longer and meals restore 25% more stamina."},
};

}  // namespace

const UpgradeInfo& upgrade_info(Upgrade upgrade) noexcept {
    return descriptions[static_cast<std::size_t>(upgrade)];
}

float Simulation::growth_needed() const noexcept {
    return level_ == max_level ? 0.0F : growth_goals[level_ - 1];
}

float Simulation::growth_multiplier() const noexcept {
    const unsigned bonus_steps = std::clamp(feeding_combo_, 1u, 6u) - 1;
    return 1.0F + .10F * static_cast<float>(bonus_steps);
}

FoodRelation Simulation::relation_to(Species species) const noexcept {
    return food_relation(body_size_, species_parameters(species).size);
}

bool Simulation::newly_edible(Species species) const noexcept {
    return level_ > 1 && relation_to(species) == FoodRelation::swallow &&
        food_relation(sizes[level_ - 2], species_parameters(species).size) != FoodRelation::swallow;
}

void Simulation::eat(AgentId eater, AgentId prey, Vec2 position, float size, float breeding) {
    if (feeding_combo_ < std::numeric_limits<unsigned>::max()) ++feeding_combo_;
    last_meal_tick_ = tick_;
    const float fraction = std::min(1.0F, size / (0.8F * body_size_));
    const float gained = level_ == max_level ? 0.0F : size * fraction * fraction * growth_multiplier();
    growth_ += gained;
    const float previous = world_.breeding;
    world_.breeding = std::min(breeding_goal, previous + breeding * effects_.breeding_gain);
    meals_.push_back({eater, prey, position, world_.breeding - previous, gained});

    // A meal replenishes stamina: 4% of capacity plus 1% per combo layer, capped at
    // 15%; swallowing a whole fish restores twice as much as plankton or scraps.
    const unsigned capacity = effects_.sprint_capacity;
    const unsigned percent = feed_stamina_percent_base +
        std::min(feeding_combo_, feed_stamina_percent_limit - feed_stamina_percent_base);
    float restored = static_cast<float>(capacity * percent) / 100.0F;
    if (prey != 0) restored *= swallowed_fish_stamina_factor;
    restored *= effects_.feed_gain;
    stamina_ = std::min(capacity, stamina_ + static_cast<unsigned>(restored));

    // Reaching the combo threshold starts Frenzy; while frenzied every swallowed fish tops the
    // remaining countdown up by a second, capped at frenzy_max plus any Burst bonus. Plankton
    // and scraps build the combo but do not extend Frenzy, so it stays a hunting reward.
    if (feeding_combo_ >= frenzy_threshold) {
        if (frenzied()) {
            if (prey != 0) frenzy_ticks_ = std::min(frenzy_ticks_ + frenzy_extension, frenzy_max + effects_.frenzy_bonus);
        } else {
            frenzy_ticks_ = frenzy_duration + effects_.frenzy_bonus;
        }
    }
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
    statistics_.upgrades.push_back(upgrade);
    switch (upgrade) {
        case Upgrade::swift_fins: effects_.speed *= 1.12F; break;
        case Upgrade::fertile: effects_.breeding_gain *= 1.25F; break;
        case Upgrade::glow_eyes: effects_.perception *= 1.20F; break;
        case Upgrade::tight_school: effects_.counter_damage *= 1.30F; break;
        case Upgrade::burst:
            effects_.frenzy_bonus += 90;
            effects_.feed_gain *= 1.25F;
            break;
    }
    choosing_ = false;
    update_evolution();
    return true;
}

}  // namespace abyss
