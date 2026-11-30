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

constexpr SpeciesParameters reef_swimmer_parameters{
    .max_speed = 230.0F,
    .max_acceleration = 520.0F,
    .initial_energy = 62.0F,
    .initial_size = 14.0F,
    .max_body_size = 30.0F,
    .metabolism_per_second = 2.4F,
    .cruise_speed = 125.0F,
    .perception_radius = 145.0F,
    .separation_radius = 37.0F,
    .preferred_depth = 0.24F,
    .depth_tolerance = 0.27F,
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
    .preferred_depth = 0.33F,
    .depth_tolerance = 0.24F,
};

Agent make_agent(AgentId id, Species species, ColonyId colony, Vec2 position, Vec2 velocity) {
    const auto& parameters = species_parameters(species);
    Agent agent{id, species, position, velocity, parameters.initial_energy, parameters.initial_size};
    agent.colony = colony;
    return agent;
}

Vec2 random_food_position(Vec2 world_size, Zone zone, std::mt19937& random) {
    std::uniform_real_distribution<float> fraction(0.03F, 0.97F);
    const auto& band = zone_parameters(zone);
    return {world_size.x * fraction(random),
            world_size.y * std::lerp(band.top, band.bottom, fraction(random))};
}

World seeded_world(std::uint32_t seed) {
    World world{{2400.0F, 1800.0F}, {}};
    std::mt19937 random(seed);
    std::uniform_real_distribution<float> offset(-44.0F, 44.0F);
    std::uniform_real_distribution<float> angle(0.0F, 6.283185F);
    constexpr std::array<Vec2, 4> school_centers{{
        {1130.0F, 300.0F}, {670.0F, 590.0F}, {1650.0F, 950.0F}, {1700.0F, 230.0F},
    }};
    world.agents.reserve(1 + school_centers.size() * 10);
    world.agents.push_back(make_agent(1, Species::reef_swimmer, player_colony, {960.0F, 350.0F}, {}));
    AgentId id = 2;
    for (Vec2 center : school_centers) {
        const float heading = angle(random);
        const Vec2 velocity{90.0F * std::cos(heading), 90.0F * std::sin(heading)};
        for (int fish = 0; fish < 10; ++fish) {
            const Vec2 jitter{offset(random), offset(random)};
            world.agents.push_back(make_agent(id++, Species::schooling_fish, schooling_colony, center + jitter, velocity));
        }
    }
    world.food = {
        {{1008.0F, 350.0F}}, {{1070.0F, 350.0F}}, {{1130.0F, 350.0F}}, {{1190.0F, 350.0F}},
        {{1250.0F, 350.0F}}, {{1310.0F, 350.0F}}, {{907.0F, 385.0F}}, {{962.0F, 292.0F}},
    };
    constexpr std::array bands{Zone::sunlight, Zone::twilight, Zone::midnight};
    constexpr std::array<std::size_t, 3> totals{115, 190, 235};
    world.food.reserve(totals.back());
    for (std::size_t band = 0; band < bands.size(); ++band) {
        while (world.food.size() < totals[band]) {
            const Vec2 position = random_food_position(world.size, bands[band], random);
            if (length_squared(position - world.agents.front().position) > 32.0 * 32.0) {
                world.food.push_back({position});
            }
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
    const float depth_offset = parameters.preferred_depth - world.depth_at(agent.position);
    const float depth_excess = std::max(0.0F, std::abs(depth_offset) - parameters.depth_tolerance);
    const Vec2 preference{0.0F, agent.colony == player_colony ? 0.0F : std::copysign(depth_excess * 500.0F, depth_offset)};

    return cruise + forces.separation * 230.0F + forces.alignment * 1.25F
        + limited(forces.cohesion, 90.0F) * 1.30F + (walls + along_wall * 0.65F) * 250.0F + preference;
}

}  // namespace

const SpeciesParameters& species_parameters(Species species) noexcept {
    return species == Species::reef_swimmer ? reef_swimmer_parameters : schooling_fish_parameters;
}

float depth_stress(Species species, float depth_fraction) noexcept {
    const auto& parameters = species_parameters(species);
    const float pressure = std::max(0.0F, depth_fraction - zone_parameters(Zone::twilight).top) * 4.0F;
    const float outside_tolerance =
        std::max(0.0F, std::abs(depth_fraction - parameters.preferred_depth) - parameters.depth_tolerance);
    return (pressure + outside_tolerance * 5.0F) * parameters.depth_resistance;
}

Simulation::Simulation(std::uint32_t seed) : Simulation(seeded_world(seed), seed) {}

Simulation::Simulation(World world, std::uint32_t seed)
    : world_(std::move(world)), respawn_random_(seed ^ 0x9e3779b9u) {
    if (!is_finite(world_.size) || world_.size.x <= 0.0F || world_.size.y <= 0.0F) {
        throw std::invalid_argument("World dimensions must be finite and positive");
    }

    std::ranges::sort(world_.agents, {}, &Agent::id);
    if (world_.agents.size() > world_limit || population() > player_limit) {
        throw std::invalid_argument("Initial population exceeds the population limits");
    }
    AgentId previous_id = 0;
    for (std::size_t index = 0; index < world_.agents.size(); ++index) {
        Agent& agent = world_.agents[index];
        if (agent.id <= previous_id) {
            throw std::invalid_argument("Agent IDs must be positive and unique");
        }
        previous_id = agent.id;
        if (agent.species != Species::reef_swimmer && agent.species != Species::schooling_fish) {
            throw std::invalid_argument("Unknown agent species");
        }
        const auto& parameters = species_parameters(agent.species);
        if (agent.colony == 0 || !inside_world(agent.position, world_.size) || !is_finite(agent.velocity) ||
            !std::isfinite(agent.energy) || agent.energy < 0.0F || agent.energy > max_energy ||
            !std::isfinite(agent.body_size) || agent.body_size <= 0.0F ||
            agent.body_size > parameters.max_body_size) {
            throw std::invalid_argument("Agent state is outside the world or invalid");
        }

        agent.velocity = limited(agent.velocity, parameters.max_speed);
        agent.facing = length_squared(agent.velocity) > 0.0 ? normalized(agent.velocity) : Vec2{1.0F, 0.0F};
    }
    update_leader();
    if (game_over()) {
        throw std::invalid_argument("Initial world must contain a player colony");
    }
    next_id_ = static_cast<std::uint64_t>(previous_id) + 1;
    for (const Food& food : world_.food) {
        if (!inside_world(food.position, world_.size) || food.cooldown_ticks > Food::respawn_ticks) {
            throw std::invalid_argument("Food position or cooldown is invalid");
        }
    }
    world_.agents.reserve(world_limit);
    next_agents_.reserve(world_limit);
    neighbors_.reserve(world_limit);
    food_awards_.reserve(world_limit);
}

void Simulation::update_food() {
    food_awards_.assign(next_agents_.size(), {});
    for (Food& food : world_.food) {
        const Zone zone = zone_at(world_.depth_at(food.position));
        if (!food.active()) {
            if (--food.cooldown_ticks == 0) {
                food.position = random_food_position(world_.size, zone, respawn_random_);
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
            if (agent.energy > 0.0F && distance <= reach * reach && distance < best_distance) {
                winner = index;
                best_distance = distance;
            }
        }
        if (winner != next_agents_.size()) {
            ++food_awards_[winner].bites;
            food_awards_[winner].energy += zone_parameters(zone).food_energy;
            food.cooldown_ticks = Food::respawn_ticks;
        }
    }

    // 先裁決所有食物再成長，這一刻的成長不會擴大同一刻的攝食範圍。
    for (std::size_t index = 0; index < next_agents_.size(); ++index) {
        Agent& agent = next_agents_[index];
        const FoodAward award = food_awards_[index];
        const auto reward = static_cast<float>(award.bites);
        agent.energy = std::min(max_energy, agent.energy + award.energy);
        agent.body_size = std::min(species_parameters(agent.species).max_body_size,
                                   agent.body_size + reward * Food::growth_gain);
        agent.food_eaten += award.bites;
    }
}

void Simulation::update_population() {
    std::erase_if(next_agents_, [](const Agent& agent) { return agent.energy <= 0.0F; });
    auto players = static_cast<std::size_t>(std::ranges::count(next_agents_, player_colony, &Agent::colony));

    const std::size_t parent_count = next_agents_.size();
    for (std::size_t index = 0; index < parent_count && next_agents_.size() < world_limit; ++index) {
        Agent& parent = next_agents_[index];
        const bool is_player = parent.colony == player_colony;
        const auto& parameters = species_parameters(parent.species);
        if (parent.birth_cooldown != 0 || parent.energy < 86.0F ||
            parent.body_size < parameters.initial_size + 2.0F ||
            (is_player && (!reproduce_ || players >= player_limit)) ||
            next_id_ > std::numeric_limits<AgentId>::max()) {
            continue;
        }

        Vec2 position = parent.position + Vec2{-parent.facing.y, parent.facing.x} * (parent.body_size + 8.0F);
        position.x = std::clamp(position.x, 0.0F, world_.size.x);
        position.y = std::clamp(position.y, 0.0F, world_.size.y);
        Agent child = make_agent(static_cast<AgentId>(next_id_++), parent.species, parent.colony,
                                 position, parent.velocity);
        child.facing = parent.facing;
        child.energy = 32.0F;
        child.birth_cooldown = parent.birth_cooldown = 300;
        parent.energy -= 36.0F;
        players += is_player;
        next_agents_.push_back(child);
    }
}

void Simulation::step(std::optional<Vec2> player_target) {
    if (game_over()) {
        return;
    }
    const Agent* controlled = leader();
    next_agents_.resize(world_.agents.size());
    constexpr float dt = static_cast<float>(step_seconds);
    for (std::size_t index = 0; index < world_.agents.size(); ++index) {
        const Agent& current = world_.agents[index];
        const auto& parameters = species_parameters(current.species);
        Vec2 steering{};
        if (current.id != leader_id_) {
            steering = school_steering(world_, current, parameters, neighbors_);
            if (current.colony == player_colony) {
                steering = steering + limited(controlled->position - current.position, 220.0F) * 2.5F;
            }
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
        const float energy_rate = parameters.metabolism_per_second + depth_stress(current.species, world_.depth_at(next.position));
        next.energy = std::max(0.0F, current.energy - energy_rate * dt);
        if (next.birth_cooldown > 0) {
            --next.birth_cooldown;
        }
        next_agents_[index] = next;
    }

    update_food();
    update_population();
    world_.agents.swap(next_agents_);
    update_leader();
    ++tick_;
}

std::uint64_t Simulation::tick() const noexcept {
    return tick_;
}

const World& Simulation::world() const noexcept {
    return world_;
}

const Agent* Simulation::leader() const noexcept {
    const auto match = std::ranges::lower_bound(world_.agents, leader_id_, {}, &Agent::id);
    return match != world_.agents.end() && match->id == leader_id_ ? &*match : nullptr;
}

std::size_t Simulation::population() const noexcept {
    return static_cast<std::size_t>(std::ranges::count(world_.agents, player_colony, &Agent::colony));
}

void Simulation::update_leader() noexcept {
    if (leader() == nullptr) {
        const auto next = std::ranges::find(world_.agents, player_colony, &Agent::colony);
        leader_id_ = next == world_.agents.end() ? 0 : next->id;
    }
}

}  // namespace abyss
