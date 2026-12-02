#include "abyss/simulation.hpp"

#include "profiling.hpp"

#include <algorithm>
#include <limits>

namespace abyss {

void Simulation::update_food(TickProfile* profile) {
    const PhaseTimer timer(profile, Phase::plankton);
    // Plankton belongs to the player resource loop; wild predators eat other fish.
    // The player population is small, so scan only its existing stable index list.
    for (auto& food : world_.food) {
        const auto zone = zone_at(world_.depth_at(food.position));
        if (!food.active()) {
            if (--food.cooldown_ticks == 0) food.position = sample_in(zone);
            continue;
        }
        std::size_t winner = next_agents_.size();
        double nearest = std::numeric_limits<double>::infinity();
        const float reach = body_extent_fraction * body_size_ + Food::radius;
        for (const auto i : player_indices_) {
            if (kill_credit_[i] != 0) continue;
            if (profile) ++profile->contact_candidates;
            const auto& fish = next_agents_[i];
            const double distance = length_squared(food.position - fish.position);
            if (distance < nearest && distance <= reach * reach) {
                const auto body = fish_geometry(fish.pose());
                const float contact = body.body_radius + Food::radius;
                if (body_distance_squared(food.position, body) <= contact * contact) {
                    winner = i;
                    nearest = distance;
                }
            }
        }
        if (winner == next_agents_.size()) continue;
        eat(next_agents_[winner].id, 0, food.position, 8.0F, zone_parameters(zone).food_satiety);
        food.cooldown_ticks = Food::respawn_ticks;
    }
}

void Simulation::update_population() {
    constexpr float birth_threshold = 86.0F;
    if (birth_cooldown_ > 0) --birth_cooldown_;
    for (auto i : player_indices_) {
        if (kill_credit_[i] != 0) --population_;
    }
    if (world_.satiety > 0) empty_ticks_ = 0;
    else if (population_ > 0 && ++empty_ticks_ == starvation_interval) {
        for (auto it = player_indices_.rbegin(); it != player_indices_.rend(); ++it) {
            if (kill_credit_[*it] != 0) continue;
            auto& fish = next_agents_[*it];
            kill_credit_[*it] = fish.id;
            deaths_.push_back({fish.id, fish.species, fish.position, DeathCause::starvation});
            --population_;
            break;
        }
        empty_ticks_ = 0;
    }

    std::size_t survivors = 0;
    for (std::size_t i = 0; i < next_agents_.size(); ++i) {
        if (kill_credit_[i] == 0) next_agents_[survivors++] = next_agents_[i];
    }
    next_agents_.resize(survivors);
    if (population_ == 0 || population_ >= player_limit || world_.satiety <= birth_threshold ||
        birth_cooldown_ != 0 || next_agents_.size() >= execution_.population_limit ||
        next_id_ > std::numeric_limits<AgentId>::max()) return;

    Vec2 center{};
    for (const auto& fish : next_agents_) {
        if (fish.player()) center = center + fish.position;
    }
    center = center * (1.0F / static_cast<float>(population_));
    next_agents_.push_back({static_cast<AgentId>(next_id_++), Species::player, center, {}, body_size_});
    ++population_;
    world_.satiety -= effects_.birth_cost;
    birth_cooldown_ = birth_interval;
    progress_.record(Milestone::first_birth);
}

}  // namespace abyss
