#include "abyss/simulation.hpp"
#include "abyss/basin.hpp"

#include "profiling.hpp"

#include <algorithm>
#include <limits>

namespace abyss {

void Simulation::update_food(TickProfile* profile) {
    const PhaseTimer timer(profile, Phase::plankton);
    for (auto& site : world_.hotspots) {
        if (site.abundance < Hotspot::full_abundance) ++site.abundance;
    }
    if (!scrap_slots_.empty()) {
        shrimp_feeding_.assign(world_.food.size(), false);
        for (std::size_t i = 0; i < scrap_claims_.size(); ++i) {
            const auto slot = scrap_claims_[i];
            if (slot && kill_credit_[i] == 0 &&
                length_squared(next_agents_[i].position - world_.food[*slot].position) <= 9.0 * 9.0) {
                shrimp_feeding_[*slot] = true;
            }
        }
    }
    Vec2 low = world_.size;
    Vec2 high{};
    for (auto i : player_indices_) {
        const auto point = next_agents_[i].position;
        low = {std::min(low.x, point.x), std::min(low.y, point.y)};
        high = {std::max(high.x, point.x), std::max(high.y, point.y)};
    }
    const float reach = body_extent_fraction * body_size_ + Food::radius;
    // Conservative box check retains slot order, including simultaneous claims.
    const float padding = reach + 1.0F;
    bool remove_spent = false;
    for (std::size_t slot = 0; slot < world_.food.size(); ++slot) {
        auto& food = world_.food[slot];
        if (food.scraps) {
            if (food.lifetime > 0) --food.lifetime;
            food.position.y = std::min(world_.size.y, food.position.y + .28F);
            if (world_.basin) food.position = confine_to_basin(world_, food.position, Food::radius);
            if (!food.active()) {
                remove_spent = true;
                continue;
            }
        } else if (!food.active()) {
            if (--food.cooldown_ticks == 0) {
                food.position = food.hotspot ? sample_hotspot(*food.hotspot)
                                            : sample_in(zone_at(world_.depth_at(food.position)));
            }
            continue;
        }
        std::size_t winner = next_agents_.size();
        double nearest = std::numeric_limits<double>::infinity();
        if (food.position.x >= low.x - padding && food.position.x <= high.x + padding &&
            food.position.y >= low.y - padding && food.position.y <= high.y + padding) {
            for (const auto i : player_indices_) {
                if (kill_credit_[i] != 0 || world_.agents[i].paralysis_ticks != 0 ||
                    next_agents_[i].paralysis_ticks != 0) continue;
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
        }
        if (food.scraps) {
            if (winner != next_agents_.size()) {
                eat(next_agents_[winner].id, 0, food.position, 6.0F, 5.0F);
                --food.portions;
            } else if (!scrap_slots_.empty() && shrimp_feeding_[slot]) {
                --food.portions;
            }
            remove_spent = remove_spent || food.portions == 0;
            continue;
        }
        if (winner == next_agents_.size()) continue;
        const auto zone = zone_at(world_.depth_at(food.position));
        eat(next_agents_[winner].id, 0, food.position, 8.0F, zone_parameters(zone).food_breeding);
        food.cooldown_ticks = Food::respawn_ticks;
        const auto site = food.hotspot ? world_.hotspots.begin() + *food.hotspot :
            std::ranges::find_if(world_.hotspots, [&](const Hotspot& anchor) {
                return length_squared(food.position - anchor.center) <= anchor.radius * anchor.radius;
            });
        if (site != world_.hotspots.end()) {
            site->abundance -= std::min(site->abundance, Hotspot::harvest_cost);
            const auto depleted = Hotspot::full_abundance - site->abundance;
            food.cooldown_ticks += (2 * Food::respawn_ticks * depleted) / Hotspot::full_abundance;
        }
    }
    if (remove_spent) std::erase_if(world_.food, [](const Food& food) { return food.scraps && !food.active(); });
}

void Simulation::update_population() {
    for (auto i : player_indices_) {
        if (kill_credit_[i] != 0) {
            --population_;
            ++statistics_.losses;
        }
    }

    std::size_t survivors = 0;
    for (std::size_t i = 0; i < next_agents_.size(); ++i) {
        if (kill_credit_[i] == 0) next_agents_[survivors++] = next_agents_[i];
    }
    next_agents_.resize(survivors);
    if (population_ == 0 || population_ >= school_capacity() || world_.breeding < breeding_goal ||
        next_agents_.size() >= execution_.population_limit ||
        next_id_ > std::numeric_limits<AgentId>::max()) return;

    Vec2 center{};
    for (const auto& fish : next_agents_) {
        if (fish.player()) center = center + fish.position;
    }
    center = center * (1.0F / static_cast<float>(population_));
    if (world_.basin) center = confine_to_basin(world_, center, body_size_);
    birth_ = static_cast<AgentId>(next_id_++);
    next_agents_.push_back({*birth_, Species::player, center, {}, body_size_});
    ++population_;
    statistics_.peak_population = std::max(statistics_.peak_population, population_);
    world_.breeding = 0;
    progress_.record(Milestone::first_birth);
}

}  // namespace abyss
