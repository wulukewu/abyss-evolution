#include "steering.hpp"

#include <algorithm>
#include <limits>
#include <tuple>

namespace abyss {

void Simulation::resolve_predation() {
    predation_claims_.clear();
    for (std::size_t predator = 0; predator < next_agents_.size(); ++predator) {
        const Agent& attacker = next_agents_[predator];
        if ((attacker.species != Species::hunter && attacker.species != Species::apex_predator) ||
            attacker.bite_cooldown != 0 || attacker.energy >= 94.0F || attacker.energy <= 0.0F ||
            attacker.behavior == Behavior::flee || attacker.behavior == Behavior::regroup) {
            continue;
        }
        double best_distance = std::numeric_limits<double>::infinity();
        std::size_t target = next_agents_.size();
        for (std::size_t prey = 0; prey < next_agents_.size(); ++prey) {
            const Agent& victim = next_agents_[prey];
            const double reach = (attacker.body_size + victim.body_size) * 0.72;
            const double distance = length_squared(attacker.position - victim.position);
            if (distance <= reach * reach && distance < best_distance &&
                can_prey_on(attacker, victim, colony_effects_.defense)) {
                best_distance = distance;
                target = prey;
            }
        }
        if (target != next_agents_.size()) {
            predation_claims_.push_back({predator, target, best_distance});
        }
    }

    // 一個個體每刻只提交一次；頂級掠食者先裁決，其餘按距離及 ID。
    std::ranges::sort(predation_claims_, {}, [&](const PredationClaim& claim) {
        const Agent& attacker = next_agents_[claim.predator];
        return std::tuple{attacker.species != Species::apex_predator, claim.distance_squared,
                          attacker.id, next_agents_[claim.prey].id};
    });
    for (const PredationClaim& claim : predation_claims_) {
        Agent& predator = next_agents_[claim.predator];
        Agent& prey = next_agents_[claim.prey];
        if (!can_prey_on(predator, prey, colony_effects_.defense)) {
            continue;
        }
        prey.energy = 0.0F;
        predator.energy = std::min(max_energy, predator.energy + 36.0F);
        predator.bite_cooldown = predator.species == Species::apex_predator ? 144 : 84;
    }
}

}  // namespace abyss
