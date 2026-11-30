#include "abyss/simulation.hpp"

#include "abyss/boids.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace abyss {
namespace {

constexpr SpeciesParameters player_parameters{
    .max_speed = 230.0F,
    .max_acceleration = 520.0F,
    .initial_energy = 62.0F,
    .initial_size = 14.0F,
    .max_body_size = 30.0F,
    .metabolism_per_second = 2.4F,
};
constexpr SpeciesParameters schooling_fish_parameters{
    .max_speed = 155.0F,
    .max_acceleration = 310.0F,
    .initial_energy = 58.0F,
    .initial_size = 10.0F,
    .max_body_size = 17.0F,
    .metabolism_per_second = 1.2F,
    .cruise_speed = 95.0F,
    .perception_radius = 135.0F,
    .separation_radius = 34.0F,
};

Agent make_agent(AgentId id, Species species, Vec2 position, Vec2 velocity) {
    const auto& parameters = species_parameters(species);
    return {id, species, position, velocity, parameters.initial_energy, parameters.initial_size};
}

Vec2 random_food_position(Vec2 world_size, std::mt19937& random) {
    std::uniform_real_distribution<float> fraction(0.03F, 0.97F);
    return {world_size.x * fraction(random), world_size.y * fraction(random)};
}

World seeded_world(std::uint32_t seed) {
    World world{{2400.0F, 1500.0F}, {}};
    std::mt19937 random(seed);
    std::uniform_real_distribution<float> offset(-44.0F, 44.0F);
    std::uniform_real_distribution<float> angle(0.0F, 6.283185F);
    constexpr std::array<Vec2, 4> school_centers{{
        {1130.0F, 625.0F}, {670.0F, 910.0F}, {1650.0F, 1040.0F}, {1700.0F, 350.0F},
    }};
    world.agents.reserve(1 + school_centers.size() * 10);
    world.agents.push_back(make_agent(1, Species::player, {960.0F, 675.0F}, {}));
    AgentId id = 2;
    for (Vec2 center : school_centers) {
        const float heading = angle(random);
        const Vec2 velocity{90.0F * std::cos(heading), 90.0F * std::sin(heading)};
        for (int fish = 0; fish < 10; ++fish) {
            const Vec2 jitter{offset(random), offset(random)};
            world.agents.push_back(make_agent(id++, Species::schooling_fish, center + jitter, velocity));
        }
    }
    world.food = {
        {{1008.0F, 675.0F}}, {{1070.0F, 675.0F}}, {{1140.0F, 694.0F}},
        {{907.0F, 710.0F}}, {{962.0F, 617.0F}}, {{890.0F, 631.0F}},
    };
    constexpr std::size_t food_slots = 160;
    world.food.reserve(food_slots);
    while (world.food.size() < food_slots) {
        const Vec2 position = random_food_position(world.size, random);
        // 保留出生點附近的初始操作空間，避免開始前就被動攝食。
        if (length_squared(position - world.agents.front().position) > 32.0 * 32.0) {
            world.food.push_back({position});
        }
    }
    return world;
}

bool inside_world(Vec2 position, Vec2 size) noexcept {
    return is_finite(position) && position.x >= 0.0F && position.x <= size.x
        && position.y >= 0.0F && position.y <= size.y;
}

void constrain_axis(float& position, float& velocity, float maximum) noexcept {
    position = std::clamp(position, 0.0F, maximum);
    if ((position == 0.0F && velocity < 0.0F) || (position == maximum && velocity > 0.0F)) {
        velocity = 0.0F;
    }
}

Vec2 player_steering(const Agent& player, Vec2 target) noexcept {
    constexpr double dead_zone = 7.0;
    constexpr double slowdown_distance = 85.0;
    constexpr float response = 6.0F;
    const Vec2 offset = is_finite(target) ? target - player.position : Vec2{};
    const double distance = std::sqrt(length_squared(offset));
    const auto speed_fraction = static_cast<float>(
        std::clamp((distance - dead_zone) / (slowdown_distance - dead_zone), 0.0, 1.0));
    const Vec2 desired_velocity =
        normalized(offset) * (species_parameters(player.species).max_speed * speed_fraction);
    return (desired_velocity - player.velocity) * response;
}

float wall_pressure(double position, double extent) noexcept {
    const double margin = std::min(120.0, extent / 2.0);
    const double near_wall = std::max(0.0, margin - position);
    const double far_wall = std::max(0.0, margin - (extent - position));
    return static_cast<float>((near_wall - far_wall) / margin);
}

Vec2 school_steering(const World& world, const Agent& agent, const SpeciesParameters& parameters,
                     std::vector<std::size_t>& neighbors) {
    find_neighbors_brute_force(world.agents, agent, parameters.perception_radius, neighbors);
    const BoidsForces forces = boids_forces(world.agents, agent, neighbors, parameters.separation_radius);
    const Vec2 cruise = (agent.facing * parameters.cruise_speed - agent.velocity) * 1.5F;
    const Vec2 walls{wall_pressure(agent.position.x, world.size.x),
                     wall_pressure(agent.position.y, world.size.y)};
    Vec2 along_wall{-walls.y, walls.x};
    if (along_wall.x * agent.facing.x + along_wall.y * agent.facing.y < 0.0F) {
        along_wall = along_wall * -1.0F;
    }

    return cruise + forces.separation * 230.0F + forces.alignment * 1.25F
        + limited(forces.cohesion, 90.0F) * 1.30F + (walls + along_wall * 0.65F) * 250.0F;
}

}  // namespace

const SpeciesParameters& species_parameters(Species species) noexcept {
    return species == Species::player ? player_parameters : schooling_fish_parameters;
}

Simulation::Simulation(std::uint32_t seed) : Simulation(seeded_world(seed), seed) {}

Simulation::Simulation(World world, std::uint32_t seed)
    : world_(std::move(world)), respawn_random_(seed ^ 0x9e3779b9u) {
    if (!is_finite(world_.size) || world_.size.x <= 0.0F || world_.size.y <= 0.0F) {
        throw std::invalid_argument("World dimensions must be finite and positive");
    }

    std::ranges::sort(world_.agents, {}, &Agent::id);
    std::size_t player_count = 0;
    AgentId previous_id = 0;
    for (std::size_t index = 0; index < world_.agents.size(); ++index) {
        Agent& agent = world_.agents[index];
        if (agent.id <= previous_id) {
            throw std::invalid_argument("Agent IDs must be positive and unique");
        }
        previous_id = agent.id;
        if (agent.species != Species::player && agent.species != Species::schooling_fish) {
            throw std::invalid_argument("Unknown agent species");
        }
        const auto& parameters = species_parameters(agent.species);
        if (!inside_world(agent.position, world_.size) || !is_finite(agent.velocity) ||
            !std::isfinite(agent.energy) || agent.energy < 0.0F || agent.energy > max_energy ||
            !std::isfinite(agent.body_size) || agent.body_size <= 0.0F ||
            agent.body_size > parameters.max_body_size) {
            throw std::invalid_argument("Agent state is outside the world or invalid");
        }

        agent.velocity = limited(agent.velocity, parameters.max_speed);
        agent.facing = length_squared(agent.velocity) > 0.0 ? normalized(agent.velocity) : Vec2{1.0F, 0.0F};
        if (agent.species == Species::player) {
            player_index_ = index;
            ++player_count;
        }
    }
    if (player_count != 1) {
        throw std::invalid_argument("World must contain exactly one player");
    }
    for (const Food& food : world_.food) {
        if (!inside_world(food.position, world_.size) || food.cooldown_ticks > Food::respawn_ticks) {
            throw std::invalid_argument("Food position or cooldown is invalid");
        }
    }
    next_agents_.resize(world_.agents.size());
    neighbors_.reserve(world_.agents.size());
    food_awards_.resize(world_.agents.size());
}

void Simulation::update_food() {
    std::ranges::fill(food_awards_, 0);
    for (Food& food : world_.food) {
        if (!food.active()) {
            if (--food.cooldown_ticks == 0) {
                food.position = random_food_position(world_.size, respawn_random_);
            }
            continue;
        }

        std::size_t winner = next_agents_.size();
        double best_distance = std::numeric_limits<double>::infinity();
        // 依 ID 由小到大檢查；距離相等時保留先找到的個體。
        for (std::size_t index = 0; index < next_agents_.size(); ++index) {
            const Agent& agent = next_agents_[index];
            const double distance = length_squared(agent.position - food.position);
            const double reach = agent.body_size + Food::radius;
            if (distance <= reach * reach && distance < best_distance) {
                winner = index;
                best_distance = distance;
            }
        }
        if (winner != next_agents_.size()) {
            ++food_awards_[winner];
            food.cooldown_ticks = Food::respawn_ticks;
        }
    }

    // 先裁決所有食物再成長，這一刻的成長不會擴大同一刻的攝食範圍。
    for (std::size_t index = 0; index < next_agents_.size(); ++index) {
        Agent& agent = next_agents_[index];
        const auto reward = static_cast<float>(food_awards_[index]);
        agent.energy = std::min(max_energy, agent.energy + reward * Food::energy_gain);
        agent.body_size = std::min(species_parameters(agent.species).max_body_size,
                                   agent.body_size + reward * Food::growth_gain);
        agent.food_eaten += food_awards_[index];
    }
}

void Simulation::step(std::optional<Vec2> player_target) {
    constexpr float dt = static_cast<float>(step_seconds);
    for (std::size_t index = 0; index < world_.agents.size(); ++index) {
        const Agent& current = world_.agents[index];
        const auto& parameters = species_parameters(current.species);
        Vec2 steering{};
        if (current.species == Species::schooling_fish) {
            steering = school_steering(world_, current, parameters, neighbors_);
        } else if (player_target) {
            steering = player_steering(current, *player_target);
        }
        Agent next = current;
        const Vec2 acceleration = limited(steering, parameters.max_acceleration);
        next.velocity = limited(current.velocity + acceleration * dt, parameters.max_speed);
        next.position = next.position + next.velocity * dt;
        constrain_axis(next.position.x, next.velocity.x, world_.size.x);
        constrain_axis(next.position.y, next.velocity.y, world_.size.y);
        if (length_squared(next.velocity) >= 1.0) {
            next.facing = normalized(next.velocity);
        }
        next.energy = std::max(0.0F, current.energy - parameters.metabolism_per_second * dt);
        next_agents_[index] = next;
    }

    update_food();
    world_.agents.swap(next_agents_);
    ++tick_;
}

std::uint64_t Simulation::tick() const noexcept {
    return tick_;
}

const World& Simulation::world() const noexcept {
    return world_;
}

const Agent& Simulation::player() const noexcept {
    return world_.agents[player_index_];
}

}  // namespace abyss
