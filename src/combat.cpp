#include "abyss/simulation.hpp"

#include "profiling.hpp"

#include <algorithm>
#include <limits>

namespace abyss {

FoodRelation food_relation(float attacker_size, float victim_size) noexcept {
    const float ratio = victim_size / attacker_size;
    if (ratio <= 0.8F) return FoodRelation::swallow;
    if (ratio >= 1.6F) return FoodRelation::danger;
    return FoodRelation::swarm;
}

void Simulation::resolve_combat(TickProfile* profile) {
    const PhaseTimer timer(profile, Phase::combat);
    constexpr float lethal = std::numeric_limits<float>::infinity();
    const auto& previous = world_.agents;
    damage_.assign(previous.size(), 0.0F);
    kill_credit_.assign(previous.size(), 0);
    float longest_move = 0.0F;
    for (std::size_t i = 0; i < previous.size(); ++i) {
        const auto distance = static_cast<float>(std::sqrt(
            length_squared(next_agents_[i].position - previous[i].position)));
        longest_move = std::max(longest_move, distance);
    }
    // Attacks are emitted in attacker-ID order against the same two pose snapshots.
    // A fish killed this tick can still attack. Only the first lethal claim pays out.
    for (std::size_t i = 0; i < previous.size(); ++i) {
        const auto& from = previous[i];
        auto& to = next_agents_[i];
        const auto attempt = [&](std::size_t j, bool sting = false) {
            const auto& victim = previous[j];
            if (kill_credit_[j] != 0) return false;
            if (sting) {
                const auto body = fish_geometry(next_agents_[j].pose());
                const float reach = body.body_radius + 0.58F * from.body_size;
                if (body_distance_squared(to.position, body) > reach * reach) return false;
            } else if (!mouth_contact(from.pose(), to.pose(), victim.pose(), next_agents_[j].pose())) return false;
            const auto relation = food_relation(from.body_size, victim.body_size);
            const bool instant = victim.player() || relation == FoodRelation::swallow;
            const bool counter = from.player() && victim.body_size > from.body_size &&
                species_parameters(victim.species).diet != Diet::peaceful;
            const float sprint_damage = from.player() && sprint_active_ && relation == FoodRelation::swarm ? 3.0F : 1.0F;
            const float damage = instant ? victim.wild_health.value_or(0.0F) :
                from.body_size * 0.022F * (counter ? effects_.counter_damage : 1.0F) * sprint_damage;
            damage_[j] = instant ? lethal : damage_[j] + damage;
            const bool killed = instant || damage_[j] >= *victim.wild_health;
            if (killed) {
                kill_credit_[j] = from.id;
                damage_[j] = lethal;
                if (!from.player() && to.attack.phase != AttackPhase::lunge) {
                    to.sated_ticks = predator_rest;
                    to.meal_position = next_agents_[j].position;
                    to.pursuit = 0;
                    to.motion = Motion::cruise;
                }
            }
            bites_.push_back({from.id, victim.id, damage, next_agents_[j].position, killed});
            return true;
        };
        if (from.player()) {
            const float reach = 1.26F * from.body_size + 1.16F * max_size_ + 2.0F * longest_move;
            const auto nearby = candidates(execution_.backend == Backend::brute ? nullptr : &agents_grid_,
                                           previous.size(), from.position, reach, scratch_.candidates);
            if (profile) profile->contact_candidates += nearby.count;
            // Pick the first touching eligible victim, in stable ID order.
            for (std::size_t n = 0; n < nearby.count; ++n) {
                const auto j = nearby[n];
                const auto& victim = previous[j];
                const auto offset = victim.position - from.position;
                if (!victim.player() && length_squared(offset) <= reach * reach &&
                    food_relation(from.body_size, victim.body_size) != FoodRelation::danger && attempt(j)) break;
            }
        } else if (to.attack.phase == AttackPhase::lunge) {
            for (auto j : player_indices_) {
                if (previous[j].body_size >= from.body_size || !attempt(j)) continue;
                to.meal_position = next_agents_[j].position;
                if (--to.attack.prey_remaining == 0) {
                    to.attack = {};
                    to.sated_ticks = predator_rest;
                    to.pursuit = 0;
                    to.motion = Motion::cruise;
                    to.pack_leader = 0;
                    to.flank = 0;
                    break;
                }
            }
        } else if (species_parameters(from.species).diet == Diet::stinger && from.sated_ticks == 0) {
            for (auto j : player_indices_) {
                if (previous[j].body_size < from.body_size && attempt(j, true)) break;
            }
        } else if (to.pursuit != 0) {
            const auto victim = std::ranges::lower_bound(previous, to.pursuit, {}, &Agent::id);
            if (victim != previous.end() && victim->id == to.pursuit && !victim->player()) {
                if (profile) ++profile->contact_candidates;
                attempt(static_cast<std::size_t>(victim - previous.begin()));
            }
        }
    }

    for (std::size_t j = 0; j < previous.size(); ++j) {
        auto& fish = next_agents_[j];
        if (const auto attacker = kill_credit_[j]; attacker != 0) {
            const auto* eater = find_agent(attacker);
            if (eater->player()) {
                eat(attacker, fish.id, fish.position, fish.body_size, 7.0F + 0.48F * fish.body_size);
                if (food_relation(eater->body_size, fish.body_size) == FoodRelation::swarm) {
                    progress_.record(Milestone::first_swarm);
                }
                if (fish.species == Species::leviathan) progress_.record(Milestone::victory);
            }
            deaths_.push_back({fish.id, fish.species, fish.position});
        } else if (fish.wild_health) {
            *fish.wild_health -= damage_[j];
        }
    }
}

}  // namespace abyss
