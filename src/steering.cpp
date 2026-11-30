#include "steering.hpp"

#include "abyss/boids.hpp"

#include <algorithm>
#include <cmath>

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

}  // namespace

bool can_prey_on(const Agent& predator, const Agent& prey, float colony_defense) noexcept {
    if (predator.id == prey.id || predator.colony == prey.colony || predator.energy <= 0.0F || prey.energy <= 0.0F) {
        return false;
    }
    const float size = prey.body_size * (prey.colony == player_colony ? colony_defense : 1.0F);
    if (predator.species == Species::hunter) {
        return (prey.species == Species::reef_swimmer || prey.species == Species::schooling_fish)
            && predator.body_size >= size * 1.25F;
    }
    return predator.species == Species::apex_predator && prey.species != Species::apex_predator
        && predator.body_size >= size * 1.16F;
}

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
                              const EvolutionEffects& colony_effects, bool regroup,
                              std::vector<std::size_t>& neighbors) {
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
    for (const Agent& other : world.agents) {
        const double distance = length_squared(other.position - agent.position);
        if (distance < threat_distance && can_prey_on(other, agent, colony_effects.defense)) {
            threat = &other;
            threat_distance = distance;
        }
        if (distance < prey_distance && can_prey_on(agent, other, colony_effects.defense)) {
            prey = &other;
            prey_distance = distance;
        }
    }
    // 逃生是獨立的優先分支，避免凝聚、食物或跟隨力抵銷逃離方向。
    if (threat) {
        const Vec2 away = threat_distance == 0.0 ? agent.facing : agent.position - threat->position;
        return {swim_in_direction(agent, away, max_speed), Behavior::flee};
    }
    if (prey && !falling_in && agent.bite_cooldown == 0 && agent.energy < 94.0F) {
        return {swim_in_direction(agent, prey->position - agent.position, max_speed), Behavior::hunt};
    }

    find_neighbors_brute_force(world.agents, agent, radius, neighbors);
    const BoidsForces forces = boids_forces(world.agents, agent, neighbors, parameters.separation_radius);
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
        const auto speed_fraction = static_cast<float>(std::clamp((leader_distance - 34.0) / 58.0, 0.0, 1.0));
        return {school + swim_in_direction(agent, toward_leader, max_speed * speed_fraction) * 1.55F,
                Behavior::regroup};
    }
    if (in_colony && leader_distance > 240.0) {
        return {school + swim_in_direction(agent, toward_leader, max_speed), Behavior::follow};
    }
    const Food* food_target = nullptr;
    double food_distance = radius_squared * (in_colony ? 2.25 : 1.0);
    for (const Food& food : world.food) {
        const double distance = length_squared(food.position - agent.position);
        if (food.active() && distance < food_distance) {
            food_target = &food;
            food_distance = distance;
        }
    }
    if (food_target && agent.energy < 93.0F) {
        return {school + swim_in_direction(agent, food_target->position - agent.position,
                                           max_speed * 0.8F), Behavior::forage};
    }
    if (in_colony) {
        return {school + limited(toward_leader, 100.0F) * 2.0F, Behavior::follow};
    }
    return {school, Behavior::wander};
}

}  // namespace abyss
