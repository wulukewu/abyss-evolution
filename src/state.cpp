#include "abyss/simulation.hpp"

#include <bit>
#include <type_traits>

namespace abyss {
namespace {

class StateDigest {
public:
    template<class T>
    void add(T value) noexcept {
        if constexpr (std::is_same_v<T, float>) {
            add(std::bit_cast<std::uint32_t>(value == 0.0F ? 0.0F : value));
        } else {
            hash ^= static_cast<std::uint64_t>(value);
            hash *= 1099511628211ULL;
        }
    }

    void add(Vec2 v) noexcept {
        add(v.x);
        add(v.y);
    }

    template<class... T>
    void fields(T... values) noexcept { (add(values), ...); }

    std::uint64_t hash = 14695981039346656037ULL;
};

}  // namespace

bool Simulation::same_state(const Simulation& other) const {
    return world_ == other.world_ && execution_.population_limit == other.execution_.population_limit &&
        respawn_random_ == other.respawn_random_ && leader_id_ == other.leader_id_ &&
        attack_target_ == other.attack_target_ && next_id_ == other.next_id_ &&
        reproduce_ == other.reproduce_ && regroup_ == other.regroup_ && boost_ticks_ == other.boost_ticks_ &&
        boost_cooldown_ == other.boost_cooldown_ && colony_effects_ == other.colony_effects_ &&
        evolution_points_ == other.evolution_points_ && evolution_tier_ == other.evolution_tier_ &&
        progress_ == other.progress_ && tick_ == other.tick_ &&
        bites_ == other.bites_ && scavenges_ == other.scavenges_ && plankton_ == other.plankton_ &&
        deaths_ == other.deaths_;
}

std::uint64_t Simulation::digest() const {
    StateDigest out;
    out.fields(world_.size, world_.replenish_npcs, execution_.population_limit, tick_, leader_id_, attack_target_,
               next_id_, reproduce_, regroup_, boost_ticks_, boost_cooldown_, evolution_points_, evolution_tier_,
               progress_.milestones, progress_.midnight_ticks, progress_.latest.has_value(),
               progress_.latest.value_or(Milestone{}));
    const auto& effects = colony_effects_;
    out.fields(effects.speed, effects.acceleration, effects.metabolism, effects.perception, effects.defense,
               effects.depth_stress, effects.birth_threshold, effects.birth_cost);
    out.add(world_.agents.size());
    for (const Agent& agent : world_.agents) {
        out.fields(agent.id, agent.species, agent.position, agent.velocity, agent.energy, agent.body_size,
                   agent.facing, agent.food_eaten, agent.colony, agent.birth_cooldown, agent.bite_cooldown,
                   agent.behavior, agent.health, agent.recovery_delay, agent.hurt_ticks, agent.bite_ticks,
                   agent.bite_target, agent.retreat_ticks, agent.feed_cooldown, agent.fed_ticks,
                   agent.food_target.has_value());
        if (agent.food_target) out.fields(agent.food_target->slot, agent.food_target->generation);
    }
    out.add(world_.food.size());
    for (const Food& food : world_.food) out.fields(food.position, food.cooldown_ticks, food.generation);
    out.add(world_.carcasses.size());
    for (const Carcass& food : world_.carcasses) {
        out.fields(food.source, food.colony, food.position, food.radius, food.energy, food.ticks_left, food.rewarded);
    }
    out.add(bites_.size());
    for (const BiteEvent& event : bites_) out.fields(event.attacker, event.victim, event.damage, event.position);
    out.add(scavenges_.size());
    for (const ScavengeEvent& event : scavenges_) out.fields(event.eater, event.source, event.energy, event.position);
    out.add(plankton_.size());
    for (const auto& event : plankton_) out.fields(event.eater, event.energy, event.portions);
    out.add(deaths_.size());
    for (const auto& event : deaths_) out.fields(event.agent, event.colony, event.position, event.cause);
    auto random = respawn_random_;
    for (std::size_t i = 0; i < std::mt19937::state_size; ++i) out.add(random());
    return out.hash;
}

}  // namespace abyss
