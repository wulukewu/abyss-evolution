#include "abyss/simulation.hpp"

#include <algorithm>
#include <array>

namespace abyss {
namespace {

struct CombatTraits {
    float base_health;
    float size_health;
    float base_damage;
    float energy_cost;
    std::uint32_t cooldown;
};

constexpr std::array traits{
    CombatTraits{25.0F, 2.0F, 6.0F, 3.0F, 31},
    CombatTraits{18.0F, 1.65F, 0.0F, 0.0F, 0},
    CombatTraits{41.0F, 2.0F, 10.0F, 4.0F, 46},
    CombatTraits{59.0F, 2.4F, 15.0F, 5.0F, 63},
};

const CombatTraits& combat_traits(Species species) noexcept {
    return traits[static_cast<std::size_t>(species)];
}

BiteStatus bite_gate(const Agent& attacker) noexcept {
    if (attacker.bite_cooldown != 0) return BiteStatus::cooldown;
    if (attacker.energy <= combat_traits(attacker.species).energy_cost) return BiteStatus::low_energy;
    return BiteStatus::ready;
}

}  // namespace

float max_health(const Agent& agent) noexcept {
    const auto& type = combat_traits(agent.species);
    return type.base_health + type.size_health * agent.body_size;
}

bool can_bite(const Agent& attacker, const Agent& victim) noexcept {
    if (attacker.colony == victim.colony || attacker.id == victim.id || !attacker.alive() || !victim.alive()) {
        return false;
    }
    switch (attacker.species) {
    case Species::reef_swimmer: return attacker.colony == player_colony;
    case Species::schooling_fish: return false;
    case Species::hunter:
        return victim.species == Species::reef_swimmer || victim.species == Species::schooling_fish;
    case Species::apex_predator: return victim.species != Species::apex_predator;
    }
    return false;
}

BiteStatus Simulation::hunt_status() const noexcept {
    if (attack_target_ == 0) return BiteStatus::no_target;
    if (!can_order_attack(attack_target_)) return BiteStatus::unavailable;
    const Agent& attacker = *leader();
    const Agent& victim = *find_agent(attack_target_);
    const BiteStatus gate = bite_gate(attacker);
    if (gate != BiteStatus::ready) return gate;
    return mouth_overlaps(attacker.pose(), victim.pose()) ? BiteStatus::ready : BiteStatus::approach;
}

std::uint32_t Simulation::maximum_bite_cooldown(const Agent& agent) const noexcept {
    return combat_traits(agent.species).cooldown;
}

void Simulation::resolve_combat() {
    bites_.clear();
    damage_.assign(next_agents_.size(), 0.0F);
    // HP 在整批接觸都確定後才扣除，雙方可同時咬死對手。
    for (std::size_t index = 0; index < next_agents_.size(); ++index) {
        Agent& attacker = next_agents_[index];
        const auto& type = combat_traits(attacker.species);
        if (attacker.bite_target == 0 || bite_gate(attacker) != BiteStatus::ready) {
            continue;
        }
        const auto victim = std::ranges::lower_bound(next_agents_, attacker.bite_target, {}, &Agent::id);
        if (victim == next_agents_.end() || victim->id != attacker.bite_target ||
            !can_bite(attacker, *victim)) {
            continue;
        }
        const auto victim_index = static_cast<std::size_t>(victim - next_agents_.begin());
        if (!mouth_contact(world_.agents[index].pose(), attacker.pose(),
                           world_.agents[victim_index].pose(), victim->pose())) {
            continue;
        }
        const float damage = (type.base_damage + 1.05F * attacker.body_size) * effects_for(*victim).defense;
        damage_[victim_index] += damage;
        attacker.energy -= type.energy_cost;
        attacker.bite_cooldown = type.cooldown;
        attacker.bite_ticks = 12;
        attacker.recovery_delay = 120;
        bites_.push_back({attacker.id, victim->id, damage, victim->position});
    }
    for (std::size_t index = 0; index < next_agents_.size(); ++index) {
        if (damage_[index] > 0.0F) {
            Agent& victim = next_agents_[index];
            victim.health = std::max(0.0F, victim.health - damage_[index]);
            victim.hurt_ticks = 15;
            victim.recovery_delay = 120;
        }
    }
}

void Simulation::recover_health() noexcept {
    for (Agent& agent : next_agents_) {
        if (agent.alive() && agent.energy > 40.0F && agent.recovery_delay == 0) {
            const bool resting_in_sunlight = agent.colony == player_colony &&
                length_squared(agent.velocity) < 100.0 * 100.0 &&
                zone_at(world_.depth_at(agent.position)) == Zone::sunlight;
            const float rate = resting_in_sunlight ? 3.3F : 2.2F;
            const float recovered = std::min(max_health(agent) - agent.health, rate * static_cast<float>(step_seconds));
            agent.health += recovered;
            agent.energy -= recovered * 0.65F;
        }
    }
}

}  // namespace abyss
