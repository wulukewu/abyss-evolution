#include "abyss/simulation.hpp"

namespace abyss {

PredatorTuning predator_tuning(Zone zone) noexcept {
    constexpr std::array tuning{
        PredatorTuning{1.0F, 33, 3}, PredatorTuning{1.25F, 30, 4}, PredatorTuning{1.5F, 25, 4},
    };
    return tuning[static_cast<std::size_t>(zone)];
}

unsigned lunge_appetite(Species species, float size, float school_size) noexcept {
    if (species == Species::leviathan) return 6;
    if (food_relation(school_size, size) != FoodRelation::danger) return 1;
    return size / school_size < 2.5F ? 3 : 4;
}

void Simulation::plan_hunts() {
    // All workers consume the same already committed poses and attack phases.
    constexpr float pack_radius = 240;
    hunt_orders_.assign(world_.agents.size(), {});
    pack_hunters_.clear();
    for (std::size_t i = 0; i < world_.agents.size(); ++i) {
        const auto& fish = world_.agents[i];
        if ((fish.species == Species::shallow_hunter || fish.species == Species::barracuda) &&
            fish.sated_ticks == 0) pack_hunters_.push_back(i);
    }
    for (const auto i : pack_hunters_) {
        const auto& leader = world_.agents[i];
        if (hunt_orders_[i].leader || leader.pursuit == 0) continue;
        const Agent* target = find_agent(leader.pursuit);
        if (!target || !target->player() || target->body_size >= leader.body_size) continue;
        const float reach = species_parameters(leader.species).perception;
        if (length_squared(target->position - leader.position) > reach * reach) continue;
        const auto limit = predator_tuning(zone_at(world_.depth_at(leader.position))).pack_limit;
        unsigned flank = 1;
        for (const auto j : pack_hunters_) {
            const auto& member = world_.agents[j];
            if (j == i || hunt_orders_[j].leader || member.species != leader.species ||
                (member.attack.phase != AttackPhase::idle && member.pack_leader != leader.id) ||
                length_squared(member.position - leader.position) > pack_radius * pack_radius) continue;
            hunt_orders_[j] = {&leader, target, flank++};
            if (flank == limit) break;
        }
        if (flank > 1) hunt_orders_[i] = {&leader, target, 0};
    }
}

}  // namespace abyss
