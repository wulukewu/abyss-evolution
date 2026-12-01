#include "steering.hpp"
#include "profiling.hpp"

#include "abyss/boids.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace abyss {
namespace {

float wall_pressure(double position, double extent) noexcept {
    const double margin = std::min(120.0, extent / 2.0);
    const double near_wall = std::max(0.0, margin - position);
    const double far_wall = std::max(0.0, margin - (extent - position));
    return static_cast<float>((near_wall - far_wall) / margin);
}

Vec2 swim_in_direction(const Agent& agent, Vec2 direction, float speed) noexcept {
    return (normalized(direction) * speed - agent.velocity) * 5.0F;
}

Steering approach_prey(const Agent& agent, const Agent& prey, float max_speed, Vec2 separation) {
    const Vec2 to_prey = prey.position - agent.position;
    Vec2 outward = normalized(to_prey) * -1.0F;
    if (outward == Vec2{}) {
        outward = agent.facing * -1.0F;
    }
    const Vec2 tangent{-outward.y, outward.x};
    const float lane = agent.id % 2 == 0 ? 1.0F : -1.0F;
    const double distance = std::sqrt(length_squared(to_prey));
    const bool reorienting = agent.bite_cooldown > 12 && distance < 105.0;
    const float reach = agent.body_size * 1.02F + prey.body_size * 0.63F;
    const Vec2 aim = prey.position + limited(prey.velocity * 0.15F, 21.0F)
        + outward * (reach + (reorienting ? 23.0F : -3.0F))
        + tangent * (lane * (reorienting ? 28.0F : (distance > 105.0 ? 32.0F : 0.0F)));
    const Vec2 desired = limited((aim - agent.position) * 5.0F + prey.velocity * 0.88F, max_speed);
    const Vec2 look = distance < 105.0 && !reorienting ? to_prey : Vec2{};
    return {(desired - agent.velocity) * 5.0F + limited(separation, 1.0F) * 145.0F,
            Behavior::hunt, prey.id, look};
}

}  // namespace

Vec2 player_steering(const Agent& player, Vec2 target, float speed_limit) noexcept {
    constexpr double dead_zone = 7.0;
    constexpr double slowdown_distance = 85.0;
    const Vec2 offset = is_finite(target) ? target - player.position : Vec2{};
    const double distance = std::sqrt(length_squared(offset));
    const auto speed_fraction = static_cast<float>(
        std::clamp((distance - dead_zone) / (slowdown_distance - dead_zone), 0.0, 1.0));
    const Vec2 desired = normalized(offset) * (speed_limit * speed_fraction);
    return (desired - player.velocity) * 6.0F;
}

Steering autonomous_steering(const World& world, const Agent& agent, const Agent& leader,
                              const EvolutionEffects& colony_effects, bool regroup, const Agent* ordered,
                              std::span<const unsigned> reservations, std::vector<std::size_t>& neighbors,
                              std::vector<std::size_t>& scratch, SteeringGrids grids, TickProfile* profile) {
    const auto& parameters = species_parameters(agent.species);
    const bool in_colony = agent.colony == player_colony;
    const bool falling_in = in_colony && regroup;
    const float max_speed = parameters.max_speed * (in_colony ? colony_effects.speed : 1.0F);
    const float radius = parameters.perception_radius * (in_colony ? colony_effects.perception : 1.0F);
    const double radius_squared = static_cast<double>(radius) * radius;
    const Agent* threat = nullptr;
    const Agent* prey = nullptr;
    double threat_distance = radius_squared;
    double prey_distance = radius_squared;
    Vec2 separation{};
    std::uint32_t retreat_left = in_colony && ordered && agent.retreat_ticks != 0 ? agent.retreat_ticks - 1 : 0;
    PhaseTimer threat_time(profile, Phase::threat);
    const auto nearby = candidates(grids.agents, world.agents.size(), agent.position, std::max(radius, 42.0F), scratch);
    if (profile) profile->threat_candidates += nearby.count;
    for (std::size_t i = 0; i < nearby.count; ++i) {
        const Agent& other = world.agents[nearby[i]];
        const double distance = length_squared(other.position - agent.position);
        const bool wounded_by_colony = other.species == Species::reef_swimmer &&
            other.bite_target == agent.id && agent.health < max_health(agent) * 0.42F;
        if (distance < threat_distance && (wounded_by_colony ||
            (other.species != Species::reef_swimmer && other.body_size >= agent.body_size * 0.80F)) &&
            can_bite(other, agent) &&
            (!in_colony || !ordered || (other.id != ordered->id && distance < 115.0 * 115.0))) {
            threat = &other;
            threat_distance = distance;
        }
        if (distance < prey_distance && agent.species != Species::reef_swimmer && can_bite(agent, other)) {
            prey = &other;
            prey_distance = distance;
        }
        if (in_colony && ordered && other.id != agent.id && other.colony == agent.colony && distance < 42.0 * 42.0) {
            const Vec2 away = distance == 0.0 ? Vec2{agent.id < other.id ? -1.0F : 1.0F, 0.0F}
                                             : normalized(agent.position - other.position);
            separation = separation + away * (1.0F - static_cast<float>(std::sqrt(distance) / 42.0));
        }
    }
    threat_time.finish();
    // 逃生是獨立的優先分支，避免凝聚、食物或跟隨力抵銷逃離方向。
    if (threat) {
        const Vec2 away = threat_distance == 0.0 ? agent.facing : agent.position - threat->position;
        return {swim_in_direction(agent, away, max_speed), Behavior::flee, 0, {}, in_colony && ordered ? 45u : 0u};
    }
    if (in_colony && ordered && can_bite(agent, *ordered)) {
        const bool critical = agent.health < max_health(agent) * 0.34F || agent.energy < 16.0F;
        if (critical || agent.retreat_ticks != 0) {
            // 低能量時可改找食物；重傷者至少先離開交戰距離。
            const Vec2 away = agent.position - ordered->position;
            retreat_left = critical ? 75u : retreat_left;
            if (length_squared(away) < 150.0 * 150.0) {
                return {swim_in_direction(agent, away == Vec2{} ? agent.facing : away, max_speed),
                        Behavior::flee, 0, {}, retreat_left};
            }
        } else {
            return approach_prey(agent, *ordered, max_speed, separation);
        }
    }
    if (prey && !falling_in && agent.bite_cooldown == 0 && (agent.energy < 94.0F || agent.hurt_ticks != 0)) {
        return {swim_in_direction(agent, prey->position - agent.position, max_speed), Behavior::hunt, prey->id};
    }

    PhaseTimer boids_time(profile, Phase::boids);
    if (profile) profile->neighbor_candidates += nearby.count;
    find_neighbors(world.agents, agent, radius, nearby, neighbors);
    const BoidsForces forces = boids_forces(world.agents, agent, neighbors, parameters.separation_radius);
    boids_time.finish();
    const Vec2 cruise = (agent.facing * parameters.cruise_speed - agent.velocity) * (falling_in ? 0.35F : 1.5F);
    const Vec2 walls{wall_pressure(agent.position.x, world.size.x),
                     wall_pressure(agent.position.y, world.size.y)};
    Vec2 along_wall{-walls.y, walls.x};
    if (along_wall.x * agent.facing.x + along_wall.y * agent.facing.y < 0.0F) {
        along_wall = along_wall * -1.0F;
    }
    const float depth_offset = parameters.preferred_depth - world.depth_at(agent.position);
    const float depth_excess = std::max(0.0F, std::abs(depth_offset) - parameters.depth_tolerance);
    const Vec2 preference{0.0F, in_colony ? 0.0F : std::copysign(depth_excess * 625.0F, depth_offset)};
    const Vec2 school = cruise + forces.separation * 230.0F + forces.alignment * 1.25F
        + limited(forces.cohesion, 90.0F) * (falling_in ? 1.85F : 1.30F)
        + (walls + along_wall * 0.65F) * 250.0F + preference;

    const Vec2 toward_leader = leader.position - agent.position;
    const double leader_distance = std::sqrt(length_squared(toward_leader));
    if (falling_in) {
        const float moving_away = leader_distance > 148.0 ? static_cast<float>(
            (leader.velocity.x * toward_leader.x + leader.velocity.y * toward_leader.y) / leader_distance) : 0.0F;
        const float effort = agent.energy > 20.0F && moving_away > 190.0F
            ? static_cast<float>(std::clamp((leader_distance - 148.0) / 112.0, 0.0, 1.0)) : 0.0F;
        const auto pace = static_cast<float>(std::clamp((leader_distance - 34.0) / 58.0, 0.0, 1.0));
        const Vec2 meeting = toward_leader + limited(leader.velocity * (0.24F * effort), 48.0F);
        return {school + swim_in_direction(agent, meeting, max_speed * pace * (1.0F + 0.22F * effort)) * 1.55F,
                Behavior::regroup, 0, {}, 0, std::nullopt, effort};
    }
    if (in_colony && leader_distance > 240.0) {
        return {school + swim_in_direction(agent, toward_leader, max_speed), Behavior::follow, 0, {}, retreat_left};
    }
    if (agent.energy < 96.0F) {
        PhaseTimer forage_time(profile, Phase::forage);
        std::optional<FoodTarget> food_target;
        std::optional<Vec2> forage_position;
        const double hunger = 1.0 - agent.energy / Simulation::max_energy;
        const double reach_squared = radius_squared * (in_colony ? 2.25 + hunger : 1.0);
        double priority = std::numeric_limits<double>::infinity();
        const double reach = std::sqrt(reach_squared);
        const auto food_candidates = candidates(grids.food, world.food.size(), agent.position, reach, scratch);
        if (profile) profile->forage_candidates += food_candidates.count;
        for (std::size_t i = 0; i < food_candidates.count; ++i) {
            const auto slot = food_candidates[i];
            const Food& food = world.food[slot];
            const double distance = length_squared(food.position - agent.position);
            if (!food.active() || distance > reach_squared ||
                (in_colony && length_squared(food.position - leader.position) > 285.0 * 285.0)) {
                continue;
            }
            const FoodTarget key{slot, food.generation};
            const bool previous = agent.food_target == key;
            const double score = distance * (previous ? 0.85 : 1.0) +
                (in_colony ? reservations[slot] * (14500.0 - hunger * 4000.0) : 0.0);
            if (score < priority) {
                priority = score;
                food_target = key;
                forage_position = food.position;
            }
        }
        const bool redirect_sated_member = in_colony && agent.energy >= 65.0F &&
                                          agent.feed_cooldown > 10 && forage_position.has_value();
        if (agent.energy < 94.0F && !redirect_sated_member) {
            const auto carcass_candidates = candidates(grids.carcasses, world.carcasses.size(), agent.position, reach, scratch);
            if (profile) profile->forage_candidates += carcass_candidates.count;
            for (std::size_t i = 0; i < carcass_candidates.count; ++i) {
                const auto& carcass = world.carcasses[carcass_candidates[i]];
                const double distance = length_squared(carcass.position - agent.position);
                if (can_scavenge(agent, carcass) && distance < reach_squared &&
                    (!in_colony || length_squared(carcass.position - leader.position) <= 285.0 * 285.0) &&
                    distance * 0.53 < priority) {
                    priority = distance * 0.53;
                    food_target.reset();
                    forage_position = carcass.position;
                }
            }
        }
        if (forage_position) {
            return {school + swim_in_direction(agent, *forage_position - agent.position, max_speed * 0.8F),
                    Behavior::forage, 0, {}, retreat_left, food_target};
        }
    }
    if (in_colony) {
        return {school + limited(toward_leader, 100.0F) * 2.0F, Behavior::follow, 0, {}, retreat_left};
    }
    return {school, Behavior::wander};
}

}  // namespace abyss
