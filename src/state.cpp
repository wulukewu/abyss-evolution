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
        random_ == other.random_ && next_id_ == other.next_id_ && tick_ == other.tick_ &&
        population_ == other.population_ && stamina_ == other.stamina_ &&
        sprint_active_ == other.sprint_active_ && sprint_held_ == other.sprint_held_ &&
        spread_ticks_ == other.spread_ticks_ && school_in_kelp_ == other.school_in_kelp_ &&
        body_size_ == other.body_size_ && growth_ == other.growth_ &&
        feeding_combo_ == other.feeding_combo_ && last_meal_tick_ == other.last_meal_tick_ &&
        frenzy_ticks_ == other.frenzy_ticks_ &&
        level_ == other.level_ &&
        effects_ == other.effects_ && progress_ == other.progress_ && statistics_ == other.statistics_ &&
        bites_ == other.bites_ && meals_ == other.meals_ && deaths_ == other.deaths_ && birth_ == other.birth_ &&
        leviathan_lairs_ == other.leviathan_lairs_ && leviathan_return_ == other.leviathan_return_;
}

std::uint64_t Simulation::digest() const {
    StateDigest out;
    out.fields(world_.size, world_.basin, world_.replenish_npcs, world_.breeding, world_.nursery.has_value(),
        world_.nursery.value_or(Vec2{}), execution_.population_limit,
        tick_, next_id_, population_, stamina_, sprint_active_, sprint_held_, spread_ticks_, school_in_kelp_, birth_.value_or(0),
        body_size_, growth_, feeding_combo_, last_meal_tick_, frenzy_ticks_,
        level_, progress_.milestones, progress_.latest.has_value(),
        progress_.latest.value_or(Milestone{}));
    out.fields(statistics_.peak_population, statistics_.losses, statistics_.kills, statistics_.upgrades.size());
    for (auto upgrade : statistics_.upgrades) out.add(upgrade);
    out.fields(effects_.speed, effects_.breeding_gain, effects_.perception, effects_.counter_damage,
        effects_.sprint_capacity, effects_.feed_gain, effects_.frenzy_bonus);
    for (const auto id : leviathan_lairs_) out.add(id);
    out.add(leviathan_return_);
    out.add(world_.hotspots.size());
    for (const auto& spot : world_.hotspots) out.fields(spot.center, spot.radius, spot.zone, spot.abundance);
    out.add(world_.ink.size());
    for (const auto& cloud : world_.ink) out.fields(cloud.center, cloud.ticks);
    out.add(world_.agents.size());
    for (const auto& fish : world_.agents) {
        out.fields(fish.id, fish.species, fish.position, fish.velocity, fish.body_size, fish.facing,
                   fish.wild_health.has_value(), fish.wild_health.value_or(0), fish.pursuit, fish.patrol_depth,
                   fish.sated_ticks, fish.meal_position, fish.motion, fish.hotspot.has_value(), fish.hotspot.value_or(0));
        out.fields(fish.attack.phase, fish.attack.ticks, fish.attack.heading, fish.attack.prey_remaining,
                   fish.pack_leader, fish.flank, fish.trait_ticks, fish.paralysis_ticks, fish.camouflaged);
    }
    out.add(world_.food.size());
    for (const auto& food : world_.food) {
        out.fields(food.position, food.cooldown_ticks, food.hotspot.has_value(), food.hotspot.value_or(0),
                   food.scraps, food.lifetime, food.portions);
    }
    out.add(bites_.size());
    for (const auto& bite : bites_) out.fields(bite.attacker, bite.victim, bite.damage, bite.position, bite.lethal);
    out.add(meals_.size());
    for (const auto& meal : meals_) out.fields(meal.eater, meal.prey, meal.position, meal.breeding, meal.growth);
    out.add(deaths_.size());
    for (const auto& death : deaths_) out.fields(death.agent, death.species, death.position);
    auto random = random_;
    for (std::size_t i = 0; i < std::mt19937::state_size; ++i) out.add(random());
    return out.hash;
}

}  // namespace abyss
