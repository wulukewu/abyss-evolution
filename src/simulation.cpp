#include "abyss/simulation.hpp"

#include "steering.hpp"
#include "profiling.hpp"
#include "thread_pool.hpp"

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
constexpr SpeciesParameters hunter_parameters{
    .max_speed = 188.0F, .max_acceleration = 405.0F, .initial_energy = 68.0F,
    .initial_size = 22.0F, .max_body_size = 29.0F, .metabolism_per_second = 2.7F,
    .cruise_speed = 100.0F, .perception_radius = 170.0F, .separation_radius = 58.0F,
    .preferred_depth = 0.56F, .depth_tolerance = 0.17F, .depth_resistance = 0.72F,
};
constexpr SpeciesParameters apex_parameters{
    .max_speed = 166.0F, .max_acceleration = 315.0F, .initial_energy = 72.0F,
    .initial_size = 34.0F, .max_body_size = 42.0F, .metabolism_per_second = 2.35F,
    .cruise_speed = 82.0F, .perception_radius = 215.0F, .separation_radius = 85.0F,
    .preferred_depth = 0.86F, .depth_tolerance = 0.12F, .depth_resistance = 0.30F,
};

struct WildPopulation {
    Species species;
    ColonyId colony;
    std::size_t floor;
    std::size_t ceiling;
};

constexpr std::array wild_populations{
    WildPopulation{Species::schooling_fish, schooling_colony, 18, 56},
    WildPopulation{Species::hunter, hunter_colony, 5, 16},
    WildPopulation{Species::apex_predator, apex_colony, 2, 6},
};

Agent make_agent(AgentId id, Species species, ColonyId colony, Vec2 position, Vec2 velocity) {
    const auto& parameters = species_parameters(species);
    Agent agent{id, species, position, velocity, parameters.initial_energy, parameters.initial_size};
    agent.colony = colony;
    agent.health = max_health(agent);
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
        {1130.0F, 155.0F}, {670.0F, 590.0F}, {1650.0F, 950.0F}, {1700.0F, 230.0F},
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
    for (const auto& group : wild_populations) {
        if (group.species == Species::schooling_fish) {
            continue;
        }
        const auto zone = zone_at(species_parameters(group.species).preferred_depth);
        for (std::size_t index = 0; index < group.floor; ++index) {
            const Vec2 position = random_food_position(world.size, zone, random);
            world.agents.push_back(make_agent(id++, group.species, group.colony, position, {65.0F, 0.0F}));
        }
    }
    world.replenish_npcs = true;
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

Vec2 rotate_toward(Vec2 facing, Vec2 target) noexcept {
    const Vec2 direction = normalized(target);
    if (direction == Vec2{}) {
        return facing;
    }
    const float cross = facing.x * direction.y - facing.y * direction.x;
    const float dot = facing.x * direction.x + facing.y * direction.y;
    const float angle = std::clamp(std::atan2(cross, dot), -0.19F, 0.19F);
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    return normalized({facing.x * cosine - facing.y * sine, facing.x * sine + facing.y * cosine});
}

}  // namespace

const SpeciesParameters& species_parameters(Species species) noexcept {
    switch (species) {
    case Species::reef_swimmer: return reef_swimmer_parameters;
    case Species::schooling_fish: return schooling_fish_parameters;
    case Species::hunter: return hunter_parameters;
    case Species::apex_predator: return apex_parameters;
    }
    return schooling_fish_parameters;
}

float depth_stress(Species species, float depth_fraction) noexcept {
    const auto& parameters = species_parameters(species);
    const float pressure = std::max(0.0F, depth_fraction - zone_parameters(Zone::twilight).top) * 4.0F;
    const float outside_tolerance =
        std::max(0.0F, std::abs(depth_fraction - parameters.preferred_depth) - parameters.depth_tolerance);
    return (pressure + outside_tolerance * 5.0F) * parameters.depth_resistance;
}

Simulation::Simulation(std::uint32_t seed, Execution execution) : Simulation(seeded_world(seed), seed, execution) {}
Simulation::~Simulation() = default;
Simulation::Simulation(Simulation&&) noexcept = default;
Simulation& Simulation::operator=(Simulation&&) noexcept = default;

Simulation::Simulation(World world, std::uint32_t seed, Execution execution)
    : world_(std::move(world)), execution_(execution), respawn_random_(seed ^ 0x9e3779b9u) {
    if ((execution.backend != Backend::brute && execution.backend != Backend::grid && execution.backend != Backend::parallel) ||
        (execution.backend != Backend::parallel && execution.workers != 0) || execution.workers > 64 ||
        execution.population_limit < world_limit || execution.population_limit > 10000) {
        throw std::invalid_argument("Unsupported simulation execution configuration");
    }
    if (!is_finite(world_.size) || world_.size.x <= 0.0F || world_.size.y <= 0.0F) {
        throw std::invalid_argument("World dimensions must be finite and positive");
    }
    if (execution_.backend != Backend::brute) {
        for (auto* grid : {&agents_grid_, &food_grid_, &carcass_grid_, &moved_grid_}) {
            grid->configure(world_.size, execution_.cell_size);
        }
    }

    std::ranges::sort(world_.agents, {}, &Agent::id);
    if (world_.agents.size() > execution_.population_limit || population() > player_limit) {
        throw std::invalid_argument("Initial population exceeds the population limits");
    }
    AgentId previous_id = 0;
    for (std::size_t index = 0; index < world_.agents.size(); ++index) {
        Agent& agent = world_.agents[index];
        if (agent.id <= previous_id) {
            throw std::invalid_argument("Agent IDs must be positive and unique");
        }
        previous_id = agent.id;
        if (agent.species != Species::reef_swimmer && agent.species != Species::schooling_fish &&
            agent.species != Species::hunter && agent.species != Species::apex_predator) {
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
        if (length_squared(agent.velocity) > 0.0) {
            agent.facing = normalized(agent.velocity);
        } else {
            agent.facing = normalized(agent.facing);
            if (agent.facing == Vec2{}) {
                agent.facing = {1.0F, 0.0F};
            }
        }
        if (agent.health == -1.0F) {
            agent.health = max_health(agent);
        }
        if (!std::isfinite(agent.health) || agent.health < 0.0F || agent.health > max_health(agent)) {
            throw std::invalid_argument("Agent health is outside its allowed range");
        }
    }
    update_leader();
    if (game_over()) {
        throw std::invalid_argument("Initial world must contain a player colony");
    }
    next_id_ = static_cast<std::uint64_t>(previous_id) + 1;
    for (const Food& food : world_.food) {
        if (!inside_world(food.position, world_.size) || food.cooldown_ticks > Food::respawn_ticks ||
            food.generation == 0) {
            throw std::invalid_argument("Food position or cooldown is invalid");
        }
    }
    if (world_.carcasses.size() > carcass_limit) {
        throw std::invalid_argument("Initial carcass count exceeds its limit");
    }
    std::ranges::sort(world_.carcasses, {}, &Carcass::source);
    AgentId previous_carcass = 0;
    for (const Carcass& carcass : world_.carcasses) {
        if (carcass.source <= previous_carcass || find_agent(carcass.source) || carcass.colony == 0 ||
            carcass.colony == player_colony || !inside_world(carcass.position, world_.size) ||
            !std::isfinite(carcass.energy) || carcass.energy <= 0.0F || carcass.energy > 138.0F ||
            !std::isfinite(carcass.radius) || carcass.radius <= 0.0F || carcass.radius > Carcass::max_radius ||
            carcass.ticks_left == 0 || carcass.ticks_left > Carcass::lifetime) {
            throw std::invalid_argument("Invalid initial carcass");
        }
        previous_carcass = carcass.source;
    }
    next_id_ = std::max(next_id_, static_cast<std::uint64_t>(previous_carcass) + 1);
    world_.carcasses.reserve(carcass_limit);
    world_.agents.reserve(execution_.population_limit);
    next_agents_.reserve(execution_.population_limit);
    neighbors_.reserve(execution_.population_limit);
    food_awards_.reserve(execution_.population_limit);
    bites_.reserve(execution_.population_limit);
    damage_.reserve(execution_.population_limit);
    reservations_.resize(world_.food.size());
    scavenges_.reserve(execution_.population_limit);
    plankton_.reserve(execution_.population_limit);
    deaths_.reserve(execution_.population_limit);
    if (execution_.backend == Backend::parallel) {
        if (execution_.workers == 0) {
            execution_.workers = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
        }
        wild_indices_.reserve(execution_.population_limit);
        worker_scratch_.resize(execution_.workers);
        pool_ = std::make_unique<ThreadPool>(execution_.workers);
    }
}

float Simulation::resource_search_radius(float resource_radius) noexcept {
    constexpr float maximum = std::max({reef_swimmer_parameters.max_body_size, schooling_fish_parameters.max_body_size,
                                        hunter_parameters.max_body_size, apex_parameters.max_body_size});
    // Include growth in this tick, plus a margin for float rounding in world space.
    return body_extent_fraction * maximum + resource_radius + 0.5F;
}

void Simulation::update_food(TickProfile* profile) {
    plankton_.clear();
    food_awards_.assign(next_agents_.size(), {});
    const float search_radius = resource_search_radius(Food::radius);
    for (Food& food : world_.food) {
        const Zone zone = zone_at(world_.depth_at(food.position));
        if (!food.active()) {
            if (--food.cooldown_ticks == 0) {
                food.position = random_food_position(world_.size, zone, respawn_random_);
                ++food.generation;
            }
            continue;
        }

        std::size_t winner = next_agents_.size();
        double best_distance = std::numeric_limits<double>::infinity();
        const auto nearby = candidates(execution_.backend == Backend::brute ? nullptr : &moved_grid_,
                                       next_agents_.size(), food.position, search_radius, candidates_);
        if (profile) profile->contact_candidates += nearby.count;
        // 依 ID 由小到大檢查；距離相等時保留先找到的個體。
        for (std::size_t i = 0; i < nearby.count; ++i) {
            const auto index = nearby[i];
            const Agent& agent = next_agents_[index];
            const double distance = length_squared(agent.position - food.position);
            const double reach_bound = body_extent_fraction * agent.body_size + Food::radius;
            if (agent.alive() && distance < best_distance && distance <= reach_bound * reach_bound) {
                const auto body = fish_geometry(agent.pose());
                const double reach = body.body_radius + Food::radius;
                if (body_distance_squared(food.position, body) <= reach * reach) {
                    winner = index;
                    best_distance = distance;
                }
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
        const float before = agent.energy;
        agent.energy = std::min(max_energy, agent.energy + award.energy);
        agent.body_size = std::min(species_parameters(agent.species).max_body_size,
                                   agent.body_size + reward * Food::growth_gain);
        agent.food_eaten += award.bites;
        if (award.bites != 0) {
            agent.fed_ticks = 16;
            plankton_.push_back({agent.id, agent.energy - before, award.bites});
        }
        if (agent.food_target && !world_.valid_food_target(*agent.food_target)) {
            agent.food_target.reset();
        }
        if (agent.colony == player_colony) {
            earn_evolution(award.bites);
        }
    }
}

void Simulation::update_population() {
    deaths_.clear();
    std::erase_if(next_agents_, [&](const Agent& agent) {
        if (agent.alive()) return false;
        deaths_.push_back({agent.id, agent.colony, agent.position,
                           agent.health <= 0.0F ? DeathCause::injuries : DeathCause::starvation});
        return true;
    });
    auto players = static_cast<std::size_t>(std::ranges::count(next_agents_, player_colony, &Agent::colony));

    const std::size_t parent_count = next_agents_.size();
    for (std::size_t index = 0; index < parent_count && next_agents_.size() < execution_.population_limit; ++index) {
        Agent& parent = next_agents_[index];
        const bool is_player = parent.colony == player_colony;
        const auto& parameters = species_parameters(parent.species);
        const auto& effects = effects_for(parent);
        if (parent.birth_cooldown != 0 || parent.energy < effects.birth_threshold ||
            parent.health < max_health(parent) * 0.50F ||
            parent.body_size < parameters.initial_size + 2.0F ||
            (is_player && (!reproduce_ || players >= player_limit)) ||
            next_id_ > std::numeric_limits<AgentId>::max()) {
            continue;
        }
        const auto limit = std::ranges::find(wild_populations, parent.species, &WildPopulation::species);
        const bool species_full = !is_player && limit != wild_populations.end() &&
            std::ranges::count_if(next_agents_, [&](const Agent& agent) {
                return agent.colony != player_colony && agent.species == parent.species;
            }) >= static_cast<std::ptrdiff_t>(limit->ceiling);
        if (!is_player && (species_full || next_agents_.size() - players >= execution_.population_limit - player_limit)) {
            continue;
        }

        Vec2 position = parent.position + Vec2{-parent.facing.y, parent.facing.x} * (parent.body_size + 8.0F);
        position.x = std::clamp(position.x, 0.0F, world_.size.x);
        position.y = std::clamp(position.y, 0.0F, world_.size.y);
        Agent child = make_agent(static_cast<AgentId>(next_id_++), parent.species, parent.colony,
                                 position, parent.velocity);
        child.facing = parent.facing;
        child.energy = effects.birth_cost - 4.0F;
        child.birth_cooldown = parent.birth_cooldown = 300;
        parent.energy -= effects.birth_cost;
        players += is_player;
        next_agents_.push_back(child);
        if (is_player) {
            progress_.record(Milestone::first_birth);
        }
    }
}

void Simulation::replenish_population() {
    constexpr std::uint64_t spawn_interval = 480;
    if (!world_.replenish_npcs || (tick_ + 1) % spawn_interval != 0) {
        return;
    }
    const auto players = static_cast<std::size_t>(std::ranges::count(next_agents_, player_colony, &Agent::colony));
    if (players == 0) {
        return;
    }
    for (const auto& group : wild_populations) {
        if (next_agents_.size() - players >= execution_.population_limit - player_limit ||
            next_id_ > std::numeric_limits<AgentId>::max()) {
            break;
        }
        const auto count = std::ranges::count_if(next_agents_, [&](const Agent& agent) {
            return agent.colony != player_colony && agent.species == group.species;
        });
        if (count >= static_cast<std::ptrdiff_t>(group.floor)) {
            continue;
        }
        const auto zone = zone_at(species_parameters(group.species).preferred_depth);
        const Vec2 position = random_food_position(world_.size, zone, respawn_random_);
        if (std::ranges::none_of(next_agents_, [&](const Agent& agent) {
                return agent.colony == player_colony && length_squared(agent.position - position) < 310.0 * 310.0;
            })) {
            next_agents_.push_back(make_agent(static_cast<AgentId>(next_id_++), group.species, group.colony,
                                              position, {45.0F, 0.0F}));
        }
    }
}

void Simulation::step(std::optional<Vec2> player_target) {
    step(PlayerInput{player_target});
}

void Simulation::step(const PlayerInput& input, TickProfile* profile) {
    if (profile) *profile = {};
    if (game_over() || !evolution_options().empty()) {
        return;
    }
    PhaseTimer prepare(profile, Phase::other);
    const Agent* controlled = leader();
    next_agents_.resize(world_.agents.size());
    regroup_ = input.regroup;
    const Agent* ordered = find_agent(attack_target_);
    if (regroup_ || !ordered || length_squared(ordered->position - controlled->position) > 720.0 * 720.0) {
        clear_attack();
        ordered = nullptr;
    }
    std::ranges::fill(reservations_, 0u);
    for (const Agent& agent : world_.agents) {
        if (agent.colony == player_colony && agent.food_target && world_.valid_food_target(*agent.food_target)) {
            ++reservations_[agent.food_target->slot];
        }
    }
    constexpr float boost_cost = 7.0F;
    if (boost_cooldown_ > 0) {
        --boost_cooldown_;
    }
    const bool boost_started = input.boost && boost_cooldown_ == 0 && controlled->energy > boost_cost;
    if (boost_started) {
        boost_ticks_ = 18;
        boost_cooldown_ = 48;
    }
    constexpr float dt = static_cast<float>(step_seconds);
    prepare.finish();
    SteeringGrids grids;
    if (execution_.backend != Backend::brute) {
        PhaseTimer index(profile, Phase::index);
        agents_grid_.rebuild(world_.agents);
        food_grid_.rebuild(world_.food);
        carcass_grid_.rebuild(world_.carcasses);
        grids = {&agents_grid_, &food_grid_, &carcass_grid_};
    }
    const auto update = [&](std::size_t index, std::vector<std::size_t>& neighbors,
                            std::vector<std::size_t>& scratch, TickProfile* local_profile) {
        const Agent& current = world_.agents[index];
        const auto& parameters = species_parameters(current.species);
        const auto& effects = effects_for(current);
        if (current.colony == player_colony && current.food_target && world_.valid_food_target(*current.food_target)) {
            --reservations_[current.food_target->slot];
        }
        const bool boost = current.id == leader_id_ && boosting();
        const float speed_limit = parameters.max_speed * effects.speed * (boost ? 1.58F : 1.0F);
        Steering steering{{}, Behavior::wander};
        PhaseTimer steer_time(local_profile, Phase::steering);
        if (current.id != leader_id_) {
            steering = autonomous_steering(world_, current, *controlled, colony_effects_, regroup_, ordered,
                current.colony == player_colony ? std::span<const unsigned>(reservations_) : std::span<const unsigned>{},
                neighbors, scratch, grids, local_profile);
        } else if (boost && (!input.target || !is_finite(*input.target) ||
                             length_squared(*input.target - current.position) <= 7.0 * 7.0)) {
            steering.acceleration = player_steering(current, current.position + current.facing * 100.0F, speed_limit);
        } else if (input.target) {
            steering.acceleration = player_steering(current, *input.target, speed_limit);
        }
        steer_time.finish();
        PhaseTimer movement(local_profile, Phase::movement);
        Agent next = current;
        next.behavior = steering.behavior;
        next.bite_target = current.id == leader_id_ && ordered ? ordered->id : steering.bite_target;
        next.retreat_ticks = steering.retreat_ticks;
        next.food_target = steering.food_target;
        if (current.colony == player_colony && next.food_target) {
            ++reservations_[next.food_target->slot];
        }
        const float acceleration_limit = parameters.max_acceleration * effects.acceleration * (boost ? 1.9F : 1.0F);
        const Vec2 acceleration = limited(steering.acceleration, acceleration_limit);
        next.velocity = limited(current.velocity + acceleration * dt,
                                speed_limit * (1.0F + 0.22F * steering.catch_up));
        next.position = next.position + next.velocity * dt;
        constrain_axis(next.position.x, next.velocity.x, world_.size.x);
        constrain_axis(next.position.y, next.velocity.y, world_.size.y);
        if (steering.look != Vec2{}) {
            next.facing = rotate_toward(current.facing, steering.look);
        } else if (length_squared(next.velocity) >= 1.0) {
            next.facing = normalized(next.velocity);
        }
        const float energy_rate = parameters.metabolism_per_second * effects.metabolism
            + depth_stress(current.species, world_.depth_at(next.position)) * effects.depth_stress
            + 2.4F * steering.catch_up;
        const float burst_energy = boost_started && current.id == leader_id_ ? boost_cost : 0.0F;
        next.energy = std::max(0.0F, current.energy - energy_rate * dt - burst_energy);
        if (next.birth_cooldown > 0) {
            --next.birth_cooldown;
        }
        if (next.bite_cooldown > 0) {
            --next.bite_cooldown;
        }
        if (next.recovery_delay > 0) {
            --next.recovery_delay;
        }
        if (next.hurt_ticks > 0) {
            --next.hurt_ticks;
        }
        if (next.bite_ticks > 0) {
            --next.bite_ticks;
        }
        if (next.feed_cooldown > 0) {
            --next.feed_cooldown;
        }
        if (next.fed_ticks > 0) {
            --next.fed_ticks;
        }
        next_agents_[index] = next;
    };
    if (pool_) {
        wild_indices_.clear();
        // Only the player colony uses soft reservations. Preserve its ID order
        // and process wild agents independently against the same current snapshot.
        for (std::size_t index = 0; index < world_.agents.size(); ++index) {
            if (world_.agents[index].colony == player_colony) update(index, neighbors_, candidates_, profile);
            else wild_indices_.push_back(index);
        }
        if (profile) {
            for (auto& scratch : worker_scratch_) scratch.profile = {};
        }
        PhaseTimer dispatch(profile, Phase::dispatch);
        pool_->run(wild_indices_.size(), [&](std::size_t worker, std::size_t begin, std::size_t end) {
            auto& scratch = worker_scratch_[worker];
            for (std::size_t i = begin; i < end; ++i) {
                update(wild_indices_[i], scratch.neighbors, scratch.candidates, profile ? &scratch.profile : nullptr);
            }
        });
        dispatch.finish();
        if (profile) {
            for (const auto& scratch : worker_scratch_) {
                const auto& stats = scratch.profile;
                for (std::size_t i = 0; i < stats.nanoseconds.size(); ++i) {
                    profile->nanoseconds[i] += stats.nanoseconds[i];
                }
                profile->neighbor_candidates += stats.neighbor_candidates;
                profile->threat_candidates += stats.threat_candidates;
                profile->forage_candidates += stats.forage_candidates;
                profile->contact_candidates += stats.contact_candidates;
            }
        }
    } else {
        for (std::size_t index = 0; index < world_.agents.size(); ++index) {
            update(index, neighbors_, candidates_, profile);
        }
    }

    {
        PhaseTimer combat(profile, Phase::combat);
        resolve_combat();
    }
    if (execution_.backend != Backend::brute) {
        PhaseTimer index(profile, Phase::index);
        // Index centers only. Both contact queries cover maximum size, including
        // growth after eating plankton and between carcass bites.
        moved_grid_.rebuild(next_agents_);
    }
    {
        PhaseTimer plankton(profile, Phase::plankton);
        update_food(profile);
    }
    {
        PhaseTimer carcass(profile, Phase::carcass);
        update_carcasses(profile);
    }
    PhaseTimer population(profile, Phase::population);
    recover_health();
    update_population();
    replenish_population();
    population.finish();
    PhaseTimer publish(profile, Phase::other);
    world_.agents.swap(next_agents_);
    const AgentId previous_leader = leader_id_;
    update_leader();
    if (game_over() || find_agent(attack_target_) == nullptr) {
        clear_attack();
    }
    if (previous_leader != leader_id_) {
        boost_ticks_ = 0;
    } else if (boost_ticks_ > 0) {
        --boost_ticks_;
    }
    ++tick_;
    update_progress();
}

std::uint64_t Simulation::tick() const noexcept {
    return tick_;
}

const World& Simulation::world() const noexcept {
    return world_;
}

const Agent* Simulation::leader() const noexcept {
    return find_agent(leader_id_);
}

const Agent* Simulation::find_agent(AgentId id) const noexcept {
    if (id == 0) {
        return nullptr;
    }
    const auto match = std::ranges::lower_bound(world_.agents, id, {}, &Agent::id);
    return match != world_.agents.end() && match->id == id ? &*match : nullptr;
}

ColonyIntent Simulation::colony_intent() const noexcept {
    return regroup_ ? ColonyIntent::regroup : attack_target_ != 0 ? ColonyIntent::attack : ColonyIntent::forage;
}

bool Simulation::can_order_attack(AgentId id) const noexcept {
    const Agent* controlled = leader();
    const Agent* victim = find_agent(id);
    return controlled && victim && evolution_options().empty() && can_bite(*controlled, *victim) &&
        length_squared(victim->position - controlled->position) <= 720.0 * 720.0;
}

bool Simulation::order_attack(AgentId id) noexcept {
    if (!can_order_attack(id)) return false;
    attack_target_ = id;
    regroup_ = false;
    return true;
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
