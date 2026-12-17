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

float wild_health_capacity(Species species, float body_size) noexcept {
    return species == Species::leviathan ? Simulation::leviathan_health : 0.85F * body_size;
}

float long_shot_chance(float attacker_size, float victim_size) noexcept {
    if (food_relation(attacker_size, victim_size) != FoodRelation::danger) return 0;
    const float reach = 1.6F * attacker_size / victim_size;
    return 0.04F * reach * reach;
}

void Simulation::resolve_combat(TickProfile* profile) {
    const PhaseTimer timer(profile, Phase::combat);
    constexpr float lethal = std::numeric_limits<float>::infinity();
    const auto& previous = world_.agents;
    damage_.assign(previous.size(), 0.0F);
    kill_credit_.assign(previous.size(), 0);
    unsigned boss_bites = 0;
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
        if (from.paralysis_ticks != 0) continue;
        const auto digest_meal = [&](Vec2 position, bool chasing_school = false) {
            const bool active_reef_hunt = chasing_school && world_.nursery &&
                tick_ >= nursery_refuge_ticks && population_ >= 8 && from.species == Species::shallow_hunter;
            to.sated_ticks = active_reef_hunt ? predator_rest / 2 : predator_rest;
            to.meal_position = position;
            to.pursuit = 0;
            to.motion = Motion::cruise;
            to.attack = {};
            to.pack_leader = 0;
            to.flank = 0;
        };
        const auto attempt = [&](std::size_t j) {
            const auto& victim = previous[j];
            if (kill_credit_[j] != 0) return false;
            if (!mouth_contact(from.pose(), to.pose(), victim.pose(), next_agents_[j].pose())) return false;
            const auto relation = food_relation(from.size(), victim.size());
            if (from.player() && victim.species == Species::leviathan) {
                // Only so many mouths fit on the Leviathan; a bite beyond that glances off.
                // Below the final level each of those mouths is also only a long shot (next block).
                if (boss_bites == leviathan_bite_slots) return true;
                ++boss_bites;
            }
            if (from.player() && relation == FoodRelation::danger) {
                // Long shot: the mouth is on a red-ring fish, but most bites glance off.
                const float roll = static_cast<float>(random_() >> 8) * 0x1p-24F;
                if (roll >= long_shot_chance(from.size(), victim.size())) return true;
                // A bite that lands wakes a resting predator, which then turns on the school.
                if (species_parameters(victim.species).diet != Diet::peaceful) next_agents_[j].sated_ticks = 0;
            }
            if (from.player() && victim.species == Species::leviathan) {
                auto& rest = next_agents_[j].sated_ticks;
                rest = std::min(rest, leviathan_bitten_rest);
            }
            const bool instant = victim.player() || relation == FoodRelation::swallow;
            const bool counter = from.player() && victim.size() > from.size() &&
                species_parameters(victim.species).diet != Diet::peaceful;
            const float sprint_damage = from.player() && sprint_active_ && relation == FoodRelation::swarm
                ? (frenzy_ticks_ != 0 ? frenzy_bite_multiplier : 3.0F) : 1.0F;
            const float damage = instant ? victim.wild_health.value_or(0.0F) :
                from.size() * 0.022F * (counter ? effects_.counter_damage : 1.0F) * sprint_damage;
            damage_[j] = instant ? lethal : damage_[j] + damage;
            const bool killed = instant || damage_[j] >= *victim.wild_health;
            if (killed) {
                kill_credit_[j] = from.id;
                damage_[j] = lethal;
                if (!from.player() && to.attack.phase != AttackPhase::lunge) digest_meal(next_agents_[j].position);
            } else if (victim.species == Species::puffer && next_agents_[j].trait_ticks == 0) {
                next_agents_[j].trait_ticks = Agent::inflation_duration + Agent::inflation_cooldown;
            }
            bites_.push_back({from.id, victim.id, damage, next_agents_[j].position, killed});
            return true;
        };
        if (from.player()) {
            const float reach = 1.26F * from.size() + 1.16F * max_size_ + 2.0F * longest_move;
            const auto nearby = candidates(execution_.backend == Backend::brute ? nullptr : &agents_grid_,
                                           previous.size(), from.position, reach, scratch_.candidates);
            if (profile) profile->contact_candidates += nearby.count;
            // Pick the first touching eligible victim, in stable ID order. Fish the bite can
            // really hurt come first; a red-ring fish is only tried when nothing else is touching.
            const auto bite_first = [&](bool long_shot) {
                for (std::size_t n = 0; n < nearby.count; ++n) {
                    const auto j = nearby[n];
                    const auto& victim = previous[j];
                    const auto offset = victim.position - from.position;
                    if (!victim.player() && length_squared(offset) <= reach * reach &&
                        (food_relation(from.size(), victim.size()) == FoodRelation::danger) == long_shot &&
                        visible_to(victim, from.position) && attempt(j)) return true;
                }
                return false;
            };
            if (!bite_first(false)) bite_first(true);
        } else if (to.attack.phase == AttackPhase::lunge) {
            for (auto j : player_indices_) {
                if (previous[j].size() >= from.size() || in_nursery_refuge(next_agents_[j].position)) continue;
                // Yellow-ring predators bounce off a frenzied school; red ones stay lethal.
                if (frenzied() && food_relation(previous[j].size(), from.size()) == FoodRelation::swarm) continue;
                if (!attempt(j)) continue;
                to.meal_position = next_agents_[j].position;
                if (--to.attack.prey_remaining == 0) {
                    digest_meal(to.meal_position, true);
                    break;
                }
            }
            if (to.attack.phase == AttackPhase::lunge && from.species == Species::angler && to.pursuit != 0) {
                const auto victim = std::ranges::lower_bound(previous, to.pursuit, {}, &Agent::id);
                if (victim != previous.end() && victim->id == to.pursuit && !victim->player()) {
                    const auto j = static_cast<std::size_t>(victim - previous.begin());
                    if (attempt(j) && kill_credit_[j] == from.id) digest_meal(next_agents_[j].position);
                }
            }
        } else if (from.species == Species::jellyfish && from.trait_ticks == 0) {
            for (auto j : player_indices_) {
                auto& victim = next_agents_[j];
                if (kill_credit_[j] != 0 || victim.size() >= from.size() || victim.paralysis_ticks != 0) continue;
                const auto body = fish_geometry(victim.pose());
                const float reach = body.body_radius + .58F * from.size();
                if (body_distance_squared(to.position, body) > reach * reach) continue;
                victim.paralysis_ticks = Agent::paralysis_duration;
                victim.velocity = {};
                to.trait_ticks = Agent::sting_cooldown;
                break;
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
                ++statistics_.kills;
                eat(attacker, fish.id, fish.position, fish.body_size, 7.0F + 0.48F * fish.body_size);
                if (food_relation(eater->size(), previous[j].size()) == FoodRelation::swarm) {
                    progress_.record(Milestone::first_swarm);
                }
                if (fish.species == Species::leviathan) progress_.record(Milestone::victory);
            } else {
                world_.food.push_back({fish.position, 0, std::nullopt, true, Food::scrap_duration, 3});
            }
            deaths_.push_back({fish.id, fish.species, fish.position});
        } else if (fish.wild_health) {
            *fish.wild_health -= damage_[j];
        }
    }
}

}  // namespace abyss
