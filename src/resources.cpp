#include "abyss/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace abyss {

bool World::valid_food_target(FoodTarget target) const noexcept {
    return target.slot < food.size() && food[target.slot].active() && food[target.slot].generation == target.generation;
}

bool can_scavenge(const Agent& agent, const Carcass& carcass) noexcept {
    return agent.alive() && agent.colony != carcass.colony && carcass.energy > 0.0F && carcass.ticks_left != 0;
}

ScavengeStatus scavenge_status(const Agent& agent, const Carcass& carcass) noexcept {
    if (!can_scavenge(agent, carcass)) return ScavengeStatus::unavailable;
    if (agent.feed_cooldown != 0) return ScavengeStatus::cooldown;
    if (agent.energy >= 96.0F) return ScavengeStatus::full;
    const auto body = fish_geometry(agent.pose());
    const double reach = body.body_radius + carcass.radius;
    return body_distance_squared(carcass.position, body) <= reach * reach
        ? ScavengeStatus::ready : ScavengeStatus::approach;
}

void Simulation::update_carcasses(TickProfile* profile) {
    scavenges_.clear();
    for (Carcass& carcass : world_.carcasses) {
        --carcass.ticks_left;
        if (carcass.ticks_left == 0) continue;
        const auto nearby = candidates(execution_.backend == Backend::brute ? nullptr : &moved_grid_,
                                       next_agents_.size(), carcass.position, resource_search_radius(carcass.radius),
                                       candidates_);
        while (carcass.energy > 0.0F) {
            Agent* winner = nullptr;
            std::tuple<float, double, AgentId> best{};
            if (profile) profile->contact_candidates += nearby.count;
            for (std::size_t i = 0; i < nearby.count; ++i) {
                Agent& agent = next_agents_[nearby[i]];
                if (scavenge_status(agent, carcass) != ScavengeStatus::ready) {
                    continue;
                }
                const auto priority = std::tuple{agent.energy, length_squared(carcass.position - agent.position), agent.id};
                if (!winner || priority < best) {
                    winner = &agent;
                    best = priority;
                }
            }
            if (!winner) {
                break;
            }
            const float energy = std::min({Carcass::max_share, carcass.energy, max_energy - winner->energy});
            carcass.energy -= energy;
            winner->energy += energy;
            winner->body_size = std::min(species_parameters(winner->species).max_body_size,
                                          winner->body_size + energy * 0.035F);
            winner->feed_cooldown = 27;
            winner->fed_ticks = 16;
            ++winner->food_eaten;
            scavenges_.push_back({winner->id, carcass.source, energy, carcass.position});
            if (!carcass.rewarded && winner->colony == player_colony) {
                earn_evolution(1);
                carcass.rewarded = true;
            }
        }
    }
    std::erase_if(world_.carcasses, [](const Carcass& carcass) {
        return carcass.ticks_left == 0 || carcass.energy <= 0.0F;
    });
    // 死亡只在這一刻掃描一次；玩家或飢餓死亡不會產生資源。
    for (const Agent& agent : next_agents_) {
        if (world_.carcasses.size() >= carcass_limit) {
            break;
        }
        if (agent.health <= 0.0F && agent.energy > 0.0F && agent.colony != player_colony) {
            // 僅這一批的傷害所造成的死亡可產生新資源。
            const auto index = static_cast<std::size_t>(&agent - next_agents_.data());
            if (damage_[index] > 0.0F) {
                const float radius = std::clamp(agent.body_size * 0.43F, 7.0F, Carcass::max_radius);
                world_.carcasses.push_back({agent.id, agent.colony, agent.position, radius, 12.0F + agent.body_size * 3.0F});
            }
        }
    }
}

}  // namespace abyss
