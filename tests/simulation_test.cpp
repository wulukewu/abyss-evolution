#include "abyss/boids.hpp"
#include "abyss/simulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

using namespace abyss;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

bool near(double left, double right, double tolerance = 0.001) {
    return std::abs(left - right) <= tolerance;
}

Agent fixture_agent(AgentId id, Species species, Vec2 position, Vec2 velocity = {}) {
    const auto& parameters = species_parameters(species);
    Agent agent{id, species, position, velocity, parameters.initial_energy, parameters.initial_size};
    agent.colony = species == Species::reef_swimmer ? player_colony : schooling_colony;
    agent.recovery_delay = 120;
    return agent;
}

const Agent& controlled(const Simulation& simulation) {
    require(simulation.leader(), "A live leader is required by this fixture");
    return *simulation.leader();
}

void choose_survival_upgrades(Simulation& simulation) {
    while (!simulation.evolution_options().empty()) {
        const auto choices = simulation.evolution_options();
        const Upgrade choice = choices.front() == Upgrade::mobility ? Upgrade::metabolism : Upgrade::depth_adaptation;
        require(simulation.choose_upgrade(choice), "A scripted choice must be offered");
    }
}

void simulation_tick() {
    Simulation simulation;
    for (std::uint64_t expected_tick = 1; expected_tick <= 120; ++expected_tick) {
        simulation.step();
        require(simulation.tick() == expected_tick, "A step must advance exactly one tick");
    }
    require(Simulation{}.tick() == 0, "A fresh simulation must start at tick zero");

    Simulation moving(World{{200.0F, 200.0F}, {
        fixture_agent(1, Species::reef_swimmer, {50.0F, 50.0F}, {60.0F, 0.0F}),
    }});
    moving.step();
    require(near(controlled(moving).position.x, 51.0), "Velocity must be integrated at 1/60 s");
}

void vector_math() {
    const Vec2 vector{3.0F, 4.0F};
    require(vector + Vec2{2.0F, -4.0F} == Vec2{5.0F, 0.0F}, "Vector addition is incorrect");
    require(vector - Vec2{1.0F, 2.0F} == Vec2{2.0F, 2.0F}, "Vector subtraction is incorrect");
    require(vector * 2.0F == Vec2{6.0F, 8.0F}, "Vector scaling is incorrect");
    require(near(length_squared(vector), 25.0), "Squared length is incorrect");
    require(near(normalized(vector).x, 0.6) && near(normalized(vector).y, 0.8), "Unit vector is incorrect");
    require(normalized({}) == Vec2{} && limited({}, 2.0F) == Vec2{}, "Zero must stay zero");
    require(limited(vector, 7.0F) == vector, "Limiting a short vector must leave it unchanged");
    const float largest = std::numeric_limits<float>::max();
    require(near(length_squared(limited({largest, largest}, 2.0F)), 4.0), "Large finite vectors must clamp safely");
    require(!is_finite({largest, std::numeric_limits<float>::infinity()}), "Infinity must be rejected");
    require(normalized({std::numeric_limits<float>::quiet_NaN(), 0.0F}) == Vec2{}, "NaN must not normalize");
}

void seeded_world() {
    Simulation first(42);
    Simulation replay(42);
    require(first.world() == replay.world(), "Identical seeds must generate identical fixtures");
    require(first.world() != Simulation(43).world(), "A different seed must change the fixture");

    World reversed_world = first.world();
    std::ranges::reverse(reversed_world.agents);
    Simulation reversed(std::move(reversed_world), 42);
    for (int step = 0; step < 300; ++step) {
        const Vec2 aim{static_cast<float>((step * 53) % 2400), static_cast<float>((step * 37) % 1500)};
        const PlayerInput input{aim, step % 60 == 0, step % 100 < 30};
        choose_survival_upgrades(first);
        choose_survival_upgrades(replay);
        choose_survival_upgrades(reversed);
        first.step(input);
        replay.step(input);
        reversed.step(input);
        require(first.world() == replay.world() && first.progress() == replay.progress() &&
                    first.evolution_points() == replay.evolution_points(),
                "The same build, seed and inputs must reproduce committed state every tick");
    }
    require(first.world() == reversed.world(), "Initial storage order must not change agent state");
    require(first.tick() == 300 && first.progress() == reversed.progress() &&
                first.evolution_points() == reversed.evolution_points(),
            "Storage order must not change progress or shared rewards");

    AgentId previous_id = 0;
    for (const Agent& agent : first.world().agents) {
        require(agent.id > previous_id, "Agents must keep unique ordered IDs");
        previous_id = agent.id;
    }
}

void seeded_sampling() {
    // Check generation and respawn through Simulation, using X only to avoid pinning trigonometry or depth interpolation.
    Simulation normal;
    require(normal.world().food.size() > 11 && normal.world().food[11].position.x == 0x1.72ec2ap+9F,
            "Seeded food generation must use the baseline rounding for slot 11");

    Simulation respawn(World{{2400, 1800}, {controlled(normal)},
                             {{{400, 400}, 1}, {{400, 900}, 1}, {{400, 1500}, 1}}});
    respawn.step();
    constexpr std::array expected_x{0x1.06fc56p+11F, 0x1.739aaap+10F, 0x1.ef3456p+10F};
    for (std::size_t slot = 0; slot < expected_x.size(); ++slot) {
        const Food& food = respawn.world().food[slot];
        require(food.active() && food.generation == 2 && food.position.x == expected_x[slot],
                "Respawn must advance the seeded stream in slot order with baseline rounding");
    }
}

void world_bounds() {
    const Agent player = fixture_agent(1, Species::reef_swimmer, {20.0F, 5.0F}, {120.0F, 60.0F});
    const Agent fish = fixture_agent(2, Species::schooling_fish, {0.0F, 19.5F}, {-60.0F, 100.0F});
    Simulation simulation(World{{20.0F, 20.0F}, {player, fish}});
    simulation.step();

    require(controlled(simulation).position == Vec2{20.0F, 6.0F}, "Player must slide along the right wall");
    require(controlled(simulation).velocity == Vec2{0.0F, 60.0F}, "Wall must cancel outward velocity only");
    require(simulation.world().agents[1].position == Vec2{0.0F, 20.0F}, "NPC must stay inside a corner");
    require(simulation.world().agents[1].velocity == Vec2{}, "Both outward components must be cleared");

    try {
        const Simulation invalid(World{{20.0F, 20.0F}, {player, player}});
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Duplicate IDs must be rejected");
}

void player_movement() {
    Simulation simulation(World{{10000.0F, 10000.0F}, {
        fixture_agent(1, Species::reef_swimmer, {5000.0F, 5000.0F}),
    }});
    const auto& parameters = species_parameters(Species::reef_swimmer);
    const Vec2 right{9000.0F, 5000.0F};
    const Vec2 left{1000.0F, 5000.0F};
    simulation.step(controlled(simulation).position + Vec2{1.0F, -1.0F});
    require(controlled(simulation).velocity == Vec2{}, "A pointer near the player must not cause jitter");

    for (int step = 0; step < 180; ++step) {
        const Vec2 previous_velocity = controlled(simulation).velocity;
        simulation.step(right);
        const Vec2 velocity = controlled(simulation).velocity;
        require(std::sqrt(length_squared(velocity - previous_velocity)) <=
                    parameters.max_acceleration * Simulation::step_seconds + 0.001,
                "Player acceleration must stay within its limit");
        require(std::sqrt(length_squared(velocity)) <= parameters.max_speed + 0.001,
                "Player speed must stay within its limit");
    }
    require(controlled(simulation).position.x > 5400.0F, "Player must move toward the pointer");
    require(near(controlled(simulation).velocity.x, parameters.max_speed), "Player should approach cruise speed");

    simulation.step(left);
    require(controlled(simulation).velocity.x > 0.0F, "Opposite input must not reverse velocity instantly");
    for (int step = 0; step < 120; ++step) {
        simulation.step(left);
    }
    require(controlled(simulation).velocity.x < 0.0F && controlled(simulation).facing.x < 0.0F,
            "Sustained opposite input must turn the player");
    for (int step = 0; step < 180; ++step) {
        simulation.step(controlled(simulation).position);
    }
    require(length_squared(controlled(simulation).velocity) < 0.001, "Aiming at the center must brake smoothly");
    simulation.step(Vec2{std::numeric_limits<float>::infinity(), 0.0F});
    require(is_finite(controlled(simulation).position), "Nonfinite input must not poison player state");
}

void brute_force_neighbors() {
    const std::array agents{
        fixture_agent(1, Species::schooling_fish, {0.0F, 0.0F}),
        fixture_agent(2, Species::schooling_fish, {18.0F, 24.0F}),
        fixture_agent(3, Species::schooling_fish, {18.0F, 24.01F}),
        fixture_agent(4, Species::reef_swimmer, {0.0F, 0.0F}),
        fixture_agent(5, Species::schooling_fish, {0.0F, 0.0F}),
    };
    std::vector<std::size_t> neighbors;
    find_neighbors_brute_force(agents, agents[0], 30.0F, neighbors);
    require(neighbors == std::vector<std::size_t>{1, 4}, "Filter range, exact boundary, species, and self");
    find_neighbors_brute_force(agents, agents[0], 0.0F, neighbors);
    require(neighbors == std::vector<std::size_t>{4}, "Zero radius must still include overlapping neighbors");
    find_neighbors_brute_force(agents, agents[0], -1.0F, neighbors);
    require(neighbors.empty(), "Negative radii must produce no neighbors");
}

void boids_separation() {
    const std::array agents{
        fixture_agent(1, Species::schooling_fish, {20.0F, 20.0F}),
        fixture_agent(2, Species::schooling_fish, {25.0F, 20.0F}),
        fixture_agent(3, Species::schooling_fish, {20.0F, 20.0F}),
    };
    const std::array<std::size_t, 1> close_neighbor{1};
    const auto close = boids_forces(agents, agents[0], close_neighbor, 10.0F);
    require(close.separation == Vec2{-0.5F, 0.0F}, "Separation must point away with distance falloff");
    const auto edge = boids_forces(agents, agents[0], close_neighbor, 5.0F);
    require(edge.separation == Vec2{}, "Separation must stop at its shorter radius");
    const auto overlap_left = boids_forces(agents, agents[0], std::array<std::size_t, 1>{2}, 10.0F);
    const auto overlap_right = boids_forces(agents, agents[2], std::array<std::size_t, 1>{0}, 10.0F);
    require(overlap_left.separation == Vec2{-1.0F, 0.0F}
                && overlap_right.separation == Vec2{1.0F, 0.0F},
            "Overlapping fish need finite and opposite separation directions");
}

void boids_alignment() {
    const std::array agents{
        fixture_agent(1, Species::schooling_fish, {0.0F, 0.0F}, {15.0F, -5.0F}),
        fixture_agent(2, Species::schooling_fish, {10.0F, 20.0F}, {35.0F, 45.0F}),
        fixture_agent(3, Species::schooling_fish, {20.0F, 10.0F}, {5.0F, 25.0F}),
    };
    const auto forces = boids_forces(agents, agents[0], std::array<std::size_t, 2>{1, 2}, 0.0F);
    require(forces.alignment == Vec2{5.0F, 40.0F}, "Alignment must approach the mean neighbor velocity");
}

void boids_cohesion() {
    const std::array agents{
        fixture_agent(1, Species::schooling_fish, {15.0F, 5.0F}),
        fixture_agent(2, Species::schooling_fish, {5.0F, 20.0F}),
        fixture_agent(3, Species::schooling_fish, {15.0F, 30.0F}),
    };
    const auto forces = boids_forces(agents, agents[0], std::array<std::size_t, 2>{1, 2}, 0.0F);
    require(forces.cohesion == Vec2{-5.0F, 20.0F}, "Cohesion must point to the local center");
    const auto alone = boids_forces(agents, agents[0], {}, 34.0F);
    require(alone.cohesion == Vec2{} && alone.alignment == Vec2{} && alone.separation == Vec2{},
            "An empty neighborhood must provide no Boids forces");
}

void schooling_tick() {
    const float largest = std::numeric_limits<float>::max();
    Simulation simulation(World{{1000.0F, 1000.0F}, {
        fixture_agent(1, Species::reef_swimmer, {50.0F, 50.0F}),
        fixture_agent(2, Species::schooling_fish, {300.0F, 300.0F}, {largest, 0.0F}),
        fixture_agent(3, Species::schooling_fish, {360.0F, 300.0F}, {-largest, 0.0F}),
        fixture_agent(4, Species::schooling_fish, {800.0F, 500.0F}),
        fixture_agent(5, Species::schooling_fish, {320.0F, 700.0F}, {36.0F, 0.0F}),
        fixture_agent(6, Species::schooling_fish, {380.0F, 700.0F}, {-36.0F, 0.0F}),
    }});
    const auto& parameters = species_parameters(Species::schooling_fish);
    const float initial_speed = simulation.world().agents[1].velocity.x;
    require(near(initial_speed, parameters.max_speed), "Extreme initial velocity must clamp safely");
    simulation.step();
    const auto& agents = simulation.world().agents;
    require(agents[1].velocity.x < initial_speed, "Neighbor steering must affect the next state");
    require(near(agents[4].velocity.x, -agents[5].velocity.x),
            "Mirror velocities must use the same immutable snapshot");
    require(near(agents[4].position.x + agents[5].position.x, 700.0),
            "Mirror positions must stay symmetric");
    require(agents[3].position.x > 800.0F && is_finite(agents[3].velocity),
            "An isolated NPC must swim autonomously");
    require(near(initial_speed - agents[1].velocity.x, parameters.max_acceleration * Simulation::step_seconds),
            "Strong steering must be capped by the NPC acceleration limit");

    Simulation head_on_wall(World{{1000.0F, 1000.0F}, {
        fixture_agent(1, Species::reef_swimmer, {50.0F, 50.0F}),
        fixture_agent(2, Species::schooling_fish, {970.0F, 500.0F}, {95.0F, 0.0F}),
    }});
    for (int step = 0; step < 180; ++step) {
        head_on_wall.step();
    }
    const Vec2 turned = head_on_wall.world().agents[1].position;
    require(turned.x <= 1000.0F && std::abs(turned.y - 500.0F) > 30.0F,
            "A head-on approach must turn along the wall instead of getting stuck");
}

void feeding_growth() {
    const Agent player = fixture_agent(1, Species::reef_swimmer, {100.0F, 100.0F});
    Simulation simulation(World{{300.0F, 300.0F}, {player}, {
        {{120.0F, 100.0F}}, {{121.3F, 100.0F}},
    }});
    const auto& parameters = species_parameters(Species::reef_swimmer);
    simulation.step();
    require(controlled(simulation).food_eaten == 1, "Food at the reach boundary must be eaten");
    require(near(controlled(simulation).energy,
                 player.energy - parameters.metabolism_per_second * Simulation::step_seconds
                     + zone_parameters(Zone::sunlight).food_energy),
            "Feeding must add exactly one reward after metabolism");
    require(near(controlled(simulation).body_size, player.body_size + Food::growth_gain),
            "Feeding must increase body size");
    require(!simulation.world().food[0].active() && simulation.world().food[1].active(),
            "Growth must not extend reach until the next tick");
    simulation.step();
    require(controlled(simulation).food_eaten == 2, "Newly reachable food must be eligible in the next tick");

    World buffet{{300.0F, 300.0F}, {player}, std::vector<Food>(30, Food{player.position})};
    Simulation full(std::move(buffet));
    full.set_reproduction_enabled(false);
    full.step();
    require(controlled(full).energy == Simulation::max_energy && controlled(full).body_size == parameters.max_body_size,
            "Energy and size must respect their caps");
    require(controlled(full).food_eaten == 30, "Two distinct foods must not share a consumption claim");

    Agent empty_player = player;
    empty_player.energy = 0.0F;
    Simulation empty(World{{300.0F, 300.0F}, {empty_player}});
    empty.step();
    require(empty.game_over() && empty.leader() == nullptr && empty.world().agents.empty(),
            "A starved last member must be removed rather than underflow energy");
}

void feeding_contention() {
    const Agent player = fixture_agent(1, Species::reef_swimmer, {50.0F, 50.0F});
    const Agent left = fixture_agent(8, Species::schooling_fish, {290.0F, 300.0F}, {40.0F, 0.0F});
    const Agent right = fixture_agent(3, Species::schooling_fish, {310.0F, 300.0F}, {-40.0F, 0.0F});
    Simulation tied(World{{600.0F, 600.0F}, {left, player, right}, {{{300.0F, 300.0F}}}});
    tied.step();
    const auto& agents = tied.world().agents;
    require(near(agents[1].position.x + agents[2].position.x, 600.0), "Contest fixture must be symmetric");
    require(agents[1].id == 3 && agents[1].food_eaten == 1 && agents[2].food_eaten == 0,
            "A tie must reward only the lowest ID, regardless of fixture order");
    require(near(agents[1].energy - agents[2].energy, zone_parameters(Zone::twilight).food_energy),
            "The losing agent must receive no energy");
    tied.step();
    require(tied.world().agents[1].food_eaten == 1 && tied.world().agents[2].food_eaten == 0,
            "An inactive food slot must not award a second bite");

    const Agent nearer_player = fixture_agent(1, Species::reef_swimmer, {300.0F, 300.0F});
    const Agent nearer_fish = fixture_agent(2, Species::schooling_fish, {305.0F, 300.0F});
    Simulation nearest(World{{600.0F, 600.0F}, {nearer_player, nearer_fish}, {{{307.0F, 300.0F}}}});
    nearest.step();
    require(controlled(nearest).food_eaten == 0 && nearest.world().agents[1].food_eaten == 1,
            "A nearer agent must beat a lower ID when distances differ");
}

void food_regeneration() {
    const Agent player = fixture_agent(1, Species::reef_swimmer, {250.0F, 250.0F});
    const World world{{500.0F, 500.0F}, {player}, {{player.position}}};
    Simulation simulation(world, 212);
    Simulation replay(world, 212);
    simulation.step();
    replay.step();
    require(simulation.world().food[0].cooldown_ticks == Food::respawn_ticks, "A bite must begin a full cooldown");
    for (std::uint32_t elapsed = 1; elapsed < Food::respawn_ticks; ++elapsed) {
        simulation.step();
        replay.step();
        require(!simulation.world().food[0].active(), "Food must stay inactive until cooldown ends");
    }
    simulation.step();
    replay.step();
    require(simulation.world().food.size() == 1 && simulation.world().food[0].active(),
            "Food must regenerate without increasing the number of slots");
    require(controlled(simulation).food_eaten == 1, "Regeneration must not feed an agent in the same tick");
    require(simulation.world().food[0].position != player.position && simulation.world() == replay.world(),
            "Regenerated food positions must be seeded and reproducible");
}

void long_running_world() {
    Simulation simulation;
    const std::size_t food_count = simulation.world().food.size();
    bool fed = false;
    bool births = false;
    bool deaths = false;
    AgentId highest_id = simulation.world().agents.back().id;
    std::size_t previous_population = simulation.world().agents.size();
    for (std::size_t step = 0; step < 3600; ++step) {
        choose_survival_upgrades(simulation);
        const Vec2 position = controlled(simulation).position;
        Vec2 target = position;
        double distance = std::numeric_limits<double>::infinity();
        for (const Food& food : simulation.world().food) {
            if (!food.active() || zone_at(simulation.world().depth_at(food.position)) != Zone::sunlight) {
                continue;
            }
            const double distance_squared = length_squared(food.position - position);
            if (distance_squared < distance) {
                target = food.position;
                distance = distance_squared;
            }
        }
        simulation.step(target);
        require(simulation.tick() == step + 1, "The long-running fixture must actually advance every tick");
        const World& world = simulation.world();
        require(world.agents.size() <= Simulation::world_limit && simulation.population() <= Simulation::player_limit
                    && world.food.size() == food_count, "Population and food slots must stay bounded");
        if (const auto* leader = simulation.leader()) {
            fed = fed || leader->food_eaten != 0;
        }
        AgentId previous_id = 0;
        std::size_t fresh_ids = 0;
        for (const Agent& agent : world.agents) {
            const auto& parameters = species_parameters(agent.species);
            require(agent.id > previous_id, "Agent IDs must remain unique");
            fresh_ids += agent.id > highest_id;
            previous_id = agent.id;
            require(is_finite(agent.position) && is_finite(agent.velocity) && is_finite(agent.facing),
                    "Agent vectors must remain finite");
            require(agent.position.x >= 0.0F && agent.position.x <= world.size.x
                        && agent.position.y >= 0.0F && agent.position.y <= world.size.y,
                    "All agents must stay inside the world");
            require(std::sqrt(length_squared(agent.velocity)) <= parameters.max_speed * simulation.effects_for(agent).speed + 0.001
                        && near(length_squared(agent.facing), 1.0),
                    "Speed and facing must remain valid");
            require(std::isfinite(agent.energy) && agent.energy > 0.0F && agent.energy <= Simulation::max_energy,
                    "Energy must stay finite and within bounds");
            require(std::isfinite(agent.body_size) && agent.body_size >= parameters.initial_size
                        && agent.body_size <= parameters.max_body_size,
                    "Size must stay finite and within bounds");
        }
        births = births || fresh_ids > 0;
        deaths = deaths || previous_population + fresh_ids > world.agents.size();
        highest_id = std::max(highest_id, previous_id);
        previous_population = world.agents.size();
        for (const Food& food : world.food) {
            require(is_finite(food.position) && food.position.x >= 0.0F && food.position.x <= world.size.x
                        && food.position.y >= 0.0F && food.position.y <= world.size.y,
                    "Every food slot must stay inside the world");
            require(food.cooldown_ticks <= Food::respawn_ticks, "Food cooldown must remain bounded");
        }
    }
    require(fed && births && deaths, "The scripted swim must exercise feeding and population turnover");
}

void colony_lifecycle() {
    Agent parent = fixture_agent(2, Species::reef_swimmer, {300.0F, 300.0F});
    parent.energy = 98.0F;
    parent.body_size = 18.0F;
    Agent wild = parent;
    wild.id = 1;
    wild.colony = 80;
    wild.position = {600.0F, 300.0F};
    Agent doomed = fixture_agent(3, Species::schooling_fish, {400.0F, 100.0F});
    doomed.energy = 0.0F;
    Simulation simulation(World{{900.0F, 900.0F}, {parent, wild, doomed}});
    require(controlled(simulation).id == 2 && simulation.population() == 1,
            "Identical species do not imply the same colony or leader");
    simulation.set_reproduction_enabled(false);
    simulation.step();
    require(simulation.population() == 1 && simulation.world().agents.back().id == 4
                && simulation.world().agents.back().colony == wild.colony,
            "Only player breeding pauses; a dead ID is not reused");
    const float before_birth = controlled(simulation).energy;
    simulation.set_reproduction_enabled(true);
    simulation.step();
    require(simulation.population() == 2 && simulation.world().agents.back().id == 5
                && simulation.world().agents.back().colony == player_colony,
            "Resuming must enable birth in the parent's colony");
    require(near(before_birth - controlled(simulation).energy, 36.04)
                && simulation.world().agents.back().energy == 32.0F, "Birth must debit its parent's energy");

    World capped{{900.0F, 900.0F}, {}};
    for (AgentId id = 1; id <= Simulation::player_limit; ++id) {
        parent.id = id;
        capped.agents.push_back(parent);
    }
    Simulation full(std::move(capped));
    full.step();
    require(full.population() == Simulation::player_limit && controlled(full).energy > 90.0F,
            "A blocked birth must not deduct energy");
}

void leader_succession() {
    Agent first = fixture_agent(4, Species::reef_swimmer, {200.0F, 200.0F});
    first.energy = 0.0F;
    Agent survivor = first;
    survivor.id = 7;
    survivor.energy = 0.06F;
    Simulation simulation(World{{900.0F, 900.0F}, {survivor, first}});
    simulation.step();
    require(!simulation.game_over() && controlled(simulation).id == 7 && simulation.population() == 1,
            "Only the surviving member should assume control");
    simulation.step();
    require(simulation.game_over() && simulation.leader() == nullptr, "Only total extinction ends the run");
    simulation.step();
    require(simulation.tick() == 2 && simulation.world().agents.empty(), "Extinction must remain terminal");
}

void ocean_zones() {
    const float twilight = zone_parameters(Zone::twilight).top;
    const float midnight = zone_parameters(Zone::midnight).top;
    require(zone_at(std::nextafter(twilight, 0.0F)) == Zone::sunlight && zone_at(twilight) == Zone::twilight
                && zone_at(std::nextafter(midnight, 0.0F)) == Zone::twilight && zone_at(midnight) == Zone::midnight,
            "Zone boundaries must have one unambiguous owner");
    require(depth_stress(Species::reef_swimmer, 0.2F) < depth_stress(Species::reef_swimmer, 0.6F)
                && depth_stress(Species::reef_swimmer, 0.6F) < depth_stress(Species::reef_swimmer, 0.9F),
            "Deeper water must cost the starter species more energy");
    Agent shallow = fixture_agent(1, Species::reef_swimmer, {500.0F, 200.0F});
    Agent deep = shallow;
    deep.position.y = 900.0F;
    Simulation sun(World{{1000.0F, 1000.0F}, {shallow}, {{shallow.position}}});
    Simulation abyss(World{{1000.0F, 1000.0F}, {deep}, {{deep.position}}});
    sun.step();
    abyss.step();
    require(controlled(abyss).energy > controlled(sun).energy + 10.0F, "Deeper food must award more energy");
    abyss.step();
    sun.step();
    require(controlled(abyss).energy < 100.0F && controlled(sun).energy < 80.0F, "Depth and metabolism are applied");

    Simulation crossing(World{{1000.0F, 1000.0F}, {shallow}});
    for (int tick = 0; tick < 230; ++tick) {
        crossing.step(Vec2{500.0F, 990.0F});
    }
    require(zone_at(crossing.world().depth_at(controlled(crossing).position)) == Zone::midnight,
            "A starter must be able to cross both boundaries with no upgrades");

    std::array<int, 3> slots{};
    const Simulation seeded;
    for (const auto& food : seeded.world().food) {
        ++slots[static_cast<std::size_t>(zone_at(seeded.world().depth_at(food.position)))];
    }
    require(slots[0] > slots[1] && slots[1] > slots[2], "Food should become rarer with depth");

    shallow.health = deep.health = 20.0F;
    shallow.recovery_delay = deep.recovery_delay = 0;
    Agent swimming = shallow;
    swimming.velocity = {200.0F, 0.0F};
    Simulation sun_rest(World{{1000, 1000}, {shallow}});
    Simulation sun_swim(World{{1000, 1000}, {swimming}});
    Simulation deep_rest(World{{1000, 1000}, {deep}});
    sun_rest.step();
    sun_swim.step(Vec2{900, 200});
    deep_rest.step();
    require(near(controlled(sun_rest).health - 20, 3.3 / 60) &&
            near(controlled(sun_swim).health - 20, 2.2 / 60) &&
            near(controlled(deep_rest).health - 20, 2.2 / 60),
            "Only a resting colony fish in sunlight gets faster recovery");
}

void hunting_and_fleeing() {
    const Agent player = fixture_agent(1, Species::reef_swimmer, {50.0F, 80.0F});
    const Agent prey = fixture_agent(2, Species::schooling_fish, {400.0F, 500.0F});
    Agent hunter = fixture_agent(3, Species::hunter, {500.0F, 500.0F});
    hunter.colony = hunter_colony;
    Simulation simulation(World{{1200.0F, 1000.0F}, {player, prey, hunter}, {{{450.0F, 500.0F}}}});
    simulation.step();
    const auto& agents = simulation.world().agents;
    require(agents[1].behavior == Behavior::flee && agents[1].velocity.x < 0.0F,
            "A nearby predator must override a tempting food source");
    require(agents[2].behavior == Behavior::hunt && agents[2].velocity.x < 0.0F,
            "A hungry hunter must pursue edible prey");
    require(depth_stress(Species::apex_predator, 0.90F) < depth_stress(Species::hunter, 0.90F),
            "The apex predator must have lower deep-water costs");

    Simulation repopulation(World{{2000.0F, 1600.0F}, {player}, {}, true}, 73);
    for (int tick = 0; tick < 479; ++tick) {
        repopulation.step();
    }
    require(repopulation.world().agents.size() == 1, "Scheduled replenishment must wait");
    repopulation.step();
    require(repopulation.world().agents.size() >= 3 && repopulation.population() == 1,
            "The spawn schedule should add wild species only");
    for (const Agent& agent : repopulation.world().agents) {
        if (agent.colony != player_colony) {
            require(zone_at(repopulation.world().depth_at(agent.position))
                        == zone_at(species_parameters(agent.species).preferred_depth),
                    "Replenished animals start in their preferred zone");
        }
    }
}

void predation_contention() {
    Agent prey = fixture_agent(1, Species::reef_swimmer, {300.0F, 300.0F});
    prey.health = 50.0F;
    Agent successor = fixture_agent(2, Species::reef_swimmer, {750.0F, 100.0F});
    Agent hunter_a = fixture_agent(4, Species::hunter, {278.0F, 300.0F});
    Agent hunter_b = fixture_agent(5, Species::hunter, {322.0F, 300.0F});
    hunter_a.colony = hunter_b.colony = hunter_colony;
    hunter_b.facing = {-1.0F, 0.0F};
    Simulation simulation(World{{900.0F, 900.0F}, {hunter_b, prey, hunter_a, successor}});
    simulation.step();
    const auto& agents = simulation.world().agents;
    require(agents.size() == 3 && controlled(simulation).id == 2,
            "A killed leader must disappear and cause succession");
    require(simulation.last_bites().size() == 2 && agents[1].bite_cooldown > 0 &&
                agents[2].bite_cooldown > 0 && agents[1].energy < 65.0F && agents[2].energy < 65.0F,
            "Both bites must land and both attackers must pay, with no direct energy reward");
    Agent wounded = prey;
    wounded.health = 20.0F;
    Simulation poisoned_meal(World{{900.0F, 900.0F}, {wounded, hunter_a, successor}, {{{317.0F, 300.0F}}}});
    poisoned_meal.step();
    require(poisoned_meal.evolution_points() == 0 && poisoned_meal.world().food[0].active(),
            "A dead victim must not eat reachable food");

    prey.body_size = 26.0F;
    prey.health = -1.0F;
    Simulation too_large(World{{900.0F, 900.0F}, {prey, hunter_a}});
    too_large.step();
    require(!too_large.game_over() && too_large.leader()->health < max_health(*too_large.leader()),
            "An attacker can damage a larger fish without killing it immediately");
    too_large.step();
    require(too_large.last_bites().empty(), "Attack cooldown must prevent consecutive bites");

    Agent apex = fixture_agent(6, Species::apex_predator, {246.0F, 300.0F});
    apex.colony = apex_colony;
    hunter_a.health = 38.0F;
    Simulation food_chain(World{{900.0F, 900.0F}, {hunter_a, apex, successor}});
    food_chain.step();
    require(food_chain.world().agents.size() == 2 && food_chain.world().agents.back().id == 6
                && food_chain.world().agents.back().bite_cooldown > 0,
            "The apex predator can consume a hunter");
}

void bite_geometry() {
    const Pose grazer{{0, 0}, {1, 0}, 10};
    const Pose rotating_prey{{23.9997F, 0}, {-0.982F, 0.189F}, 10};
    const Pose facing_grazer{rotating_prey.position, {-1, 0}, 10};
    require(mouth_contact(grazer, grazer, facing_grazer, facing_grazer) &&
            !mouth_contact(grazer, grazer, rotating_prey, rotating_prey),
            "The rotation fixture must contact only at the end-of-tick pose");
    require(mouth_contact(grazer, grazer, rotating_prey, facing_grazer),
            "A real mouth overlap at the end of the tick must not be missed by the rotating sweep");
    const Pose attacker{{0.0F, 0.0F}, {1.0F, 0.0F}, 10.0F};
    const Pose frontal{{18.2F, 0.0F}, {-1.0F, 0.0F}, 10.0F};
    require(mouth_contact(attacker, attacker, frontal, frontal), "A mouth at the front must contact the prey");
    for (const Pose miss : std::array{Pose{{0.0F, 8.0F}, {1.0F, 0.0F}, 10.0F},
                                      Pose{{-10.0F, 0.0F}, {1.0F, 0.0F}, 10.0F},
                                      Pose{{18.0F, 20.0F}, {-1.0F, 0.0F}, 10.0F}}) {
        require(!mouth_contact(attacker, attacker, miss, miss), "Side, tail, and off-axis misses must not hit");
    }
    Pose fast = attacker;
    fast.position.x = 65.0F;
    Pose moving = frontal;
    moving.position.x = 35.0F;
    Pose prey_end = moving;
    prey_end.position.x = -30.0F;
    require(mouth_contact(attacker, fast, moving, prey_end), "Crossing relative motion must not tunnel");
    const Pose turning{{0.0F, 0.0F}, {0.0F, 1.0F}, 10.0F};
    const Pose turn_prey{{9.8F, 10.2F}, {0.0F, 1.0F}, 3.0F};
    require(!mouth_contact(attacker, attacker, turn_prey, turn_prey) &&
                !mouth_contact(turning, turning, turn_prey, turn_prey) &&
                mouth_contact(attacker, turning, turn_prey, turn_prey), "The rotating mouth must sweep its arc");
    require(std::isfinite(body_distance_squared({}, fish_geometry({{}, {}, 0.0F}))),
            "Degenerate capsule must not divide by zero");

    Agent player = fixture_agent(1, Species::reef_swimmer, {300.0F, 200.0F});
    player.health = 20.0F;
    player.recovery_delay = 0;
    Simulation healing(World{{900.0F, 900.0F}, {player}});
    healing.step();
    require(healing.leader()->health > 20.0F && healing.leader()->health <= max_health(*healing.leader()) &&
                healing.leader()->energy < player.energy - 2.4F / 60.0F, "Recovery must cost energy");
}

void cooperative_combat() {
    Agent leader = fixture_agent(1, Species::reef_swimmer, {405.0F, 360.0F});
    leader.energy = 100.0F;
    Agent prey = fixture_agent(20, Species::apex_predator, {460.0F, 360.0F});
    prey.colony = apex_colony;
    prey.energy = 72.0F;
    prey.facing = {-1.0F, 0.0F};
    const World solo_world{{1000.0F, 820.0F}, {leader, prey}};
    World group_world = solo_world;
    for (const Vec2 position : std::array{Vec2{460, 310}, Vec2{510, 360}, Vec2{460, 410}, Vec2{405, 400}}) {
        Agent follower = leader;
        follower.id = static_cast<AgentId>(group_world.agents.size());
        follower.position = position;
        follower.facing = normalized(prey.position - position);
        group_world.agents.push_back(follower);
    }
    const auto hunt = [&](const World& world) {
        Simulation simulation(world);
        require(simulation.order_attack(prey.id), "A full-energy colony can order a hunt on a larger fish");
        std::vector<AgentId> biters;
        for (int tick = 0; tick < 360 && !simulation.game_over() && simulation.find_agent(prey.id); ++tick) {
            simulation.step(simulation.find_agent(prey.id)->position);
            for (const BiteEvent& bite : simulation.last_bites()) {
                if (bite.victim == prey.id && std::ranges::find(biters, bite.attacker) == biters.end()) {
                    biters.push_back(bite.attacker);
                }
            }
        }
        return std::pair{simulation.find_agent(prey.id) == nullptr, biters.size()};
    };
    const auto solo = hunt(solo_world);
    const auto group = hunt(group_world);
    require(!solo.first && group.first && group.second >= 2,
            "Real individual mouth contacts must give the group an advantage over a solo fish");

    Simulation commands(group_world);
    require(!commands.order_attack(2) && commands.order_attack(prey.id), "Friendly targets must be rejected");
    commands.step(PlayerInput{leader.position, false, true});
    require(commands.attack_target() == 0 && commands.colony_intent() == ColonyIntent::regroup,
            "Regroup must permanently cancel the attack order");
    commands.step(leader.position);
    require(commands.colony_intent() == ColonyIntent::forage, "Releasing regroup must not restore an old target");

    Agent starving_leader = leader;
    starving_leader.energy = 0.01F;
    const Agent successor = group_world.agents[2];
    Simulation succession(World{{1000, 820}, {prey, successor, starving_leader}});
    require(succession.order_attack(prey.id), "Pending order must target the original prey");
    succession.step();
    require(succession.leader() && succession.leader()->id == successor.id && !succession.find_agent(leader.id) &&
                succession.attack_target() == prey.id && succession.find_agent(prey.id),
            "Leader succession and array compaction must not retarget a pending hunt");

    group_world.agents[2].health = 2.0F;
    group_world.agents[2].position.y -= 48.0F;
    Simulation injured(group_world);
    require(injured.order_attack(prey.id), "Target should be valid");
    injured.step(leader.position);
    const Agent* retreating = injured.find_agent(2);
    require(retreating && retreating->behavior == Behavior::flee && retreating->retreat_ticks > 0,
            "An injured follower must withdraw and hold the decision");

    Agent duel = leader;
    duel.position = {300, 300};
    duel.health = 10.0F;
    Agent hunter = fixture_agent(9, Species::hunter, {324, 300});
    hunter.colony = hunter_colony;
    hunter.facing = {-1, 0};
    hunter.health = 10.0F;
    Simulation mutual(World{{900, 900}, {duel, hunter}});
    require(mutual.order_attack(hunter.id), "Duel target must be valid");
    mutual.step();
    require(mutual.last_bites().size() == 2 && mutual.game_over() && mutual.world().agents.empty(),
            "Both eligible bites must land in the same batch, even when both participants die");
    require(mutual.world().carcasses.size() == 1 && mutual.world().carcasses.front().source == hunter.id,
            "Only the defeated wild fish may produce a carcass in the mutual kill");
    duel.energy = 2.9F;
    duel.health = -1.0F;
    Simulation exhausted(World{{900, 900}, {duel, hunter}});
    require(exhausted.order_attack(hunter.id), "Low-energy attack can be ordered");
    exhausted.step();
    require(exhausted.last_bites().size() == 1 && exhausted.last_bites().front().attacker == hunter.id,
            "An unaffordable bite must not deal damage or enter cooldown");
}

void interaction_feedback() {
    Agent leader = fixture_agent(1, Species::reef_swimmer, {500, 420});
    Agent prey = fixture_agent(2, Species::schooling_fish, {520, 420});
    const auto encounter = [](Agent player, Agent target) {
        return Simulation(World{{1200, 1000}, {player, target}});
    };
    auto passive = encounter(leader, prey);
    require(passive.hunt_status() == BiteStatus::no_target && passive.can_order_attack(2) &&
            !can_bite(*passive.find_agent(2), controlled(passive)), "Prey is selectable but cannot bite");
    passive.step();
    require(passive.last_bites().empty(), "Physical overlap alone does not order a bite");
    auto distant = prey;
    distant.position.x += 80;
    auto approaching = encounter(leader, distant);
    require(approaching.order_attack(2) && approaching.hunt_status() == BiteStatus::approach,
            "Ordering a hunt from a distance does not mean contact");
    auto live = encounter(leader, prey);
    require(live.order_attack(2) && live.hunt_status() == BiteStatus::ready, "An aligned, funded mouth is ready");
    live.step();
    require(live.last_bites().size() == 1 && live.hunt_status() == BiteStatus::cooldown,
            "A committed hit must turn the status into cooldown");
    live.step();
    require(live.last_bites().empty(), "Continued contact during cooldown cannot hit again");
    auto hungry = leader;
    hungry.energy = 3.0F;
    auto low = encounter(hungry, prey);
    require(low.order_attack(2) && low.hunt_status() == BiteStatus::low_energy, "Biting must leave positive energy");
    low.step();
    require(low.last_bites().empty(), "Low-energy status must match combat");
    prey.health = 1.0F;
    auto killed = encounter(leader, prey);
    require(killed.order_attack(2), "A prey with low health can still be selected");
    killed.step();
    require(killed.last_deaths().size() == 1 && killed.last_deaths().front().cause == DeathCause::injuries &&
            killed.last_deaths().front().agent == prey.id && killed.hunt_status() == BiteStatus::no_target &&
            killed.world().carcasses.size() == 1 && killed.last_scavenges().empty(),
            "Killing releases the target; resources are available next tick, not on the killing tick");
    leader.energy = Simulation::max_energy;
    const Carcass remains{9, hunter_colony, leader.position, 7, 24};
    Simulation full(World{{1200, 1000}, {leader}, {{leader.position}}, false, {remains}});
    require(scavenge_status(controlled(full), remains) == ScavengeStatus::full,
            "A full fish cannot use the finite carcass");
    full.step();
    require(full.last_scavenges().empty() && full.last_plankton().size() == 1 &&
            full.last_plankton().front().energy < 0.2F && full.last_plankton().front().portions == 1 &&
            controlled(full).body_size > leader.body_size, "Plankton can grow a full fish without over-crediting energy");
    leader.energy = 62;
    leader.feed_cooldown = 5;
    Simulation recovering(World{{1200, 1000}, {leader}, {}, false, {remains}});
    require(scavenge_status(controlled(recovering), remains) == ScavengeStatus::cooldown,
            "Scavenge cooldown is independent of bite cooldown");
    recovering.step();
    require(recovering.last_scavenges().empty(), "A fish must wait before taking another share");
    leader.energy = 0.01F;
    Simulation starved(World{{1200, 1000}, {leader}});
    starved.step();
    require(starved.last_deaths().size() == 1 && starved.last_deaths().front().cause == DeathCause::starvation &&
            starved.world().carcasses.empty(), "Starvation does not create harvestable food");
}

void shared_resources() {
    Agent leader = fixture_agent(1, Species::reef_swimmer, {300, 240});
    Agent follower = fixture_agent(2, Species::reef_swimmer, {313, 244});
    Agent scavenger = fixture_agent(3, Species::schooling_fish, {307, 233});
    leader.energy = 38.0F;
    follower.energy = 34.0F;
    scavenger.energy = 42.0F;
    const Carcass pool{44, hunter_colony, {306, 240}, 12.0F, 37.0F};
    Simulation feeding(World{{1000, 900}, {scavenger, leader, follower}, {}, false, {pool}});
    feeding.step(leader.position);
    const auto bites = feeding.last_scavenges();
    require(bites.size() == 3 && bites[0].eater == 2 && bites[1].eater == 1 && bites[2].eater == 3,
            "Nearby hungry colony members and a wild competitor must each receive a portion");
    require(near(bites[0].energy + bites[1].energy + bites[2].energy, pool.energy) &&
                feeding.world().carcasses.empty() && feeding.evolution_points() == 1,
            "Every portion must debit the finite pool, and one carcass earns at most one point");
    feeding.step();
    require(feeding.last_scavenges().empty() && feeding.evolution_points() == 1, "No duplicate resource payout");

    Carcass expiring = pool;
    expiring.ticks_left = 1;
    Simulation timeout(World{{1000, 900}, {leader}, {}, false, {expiring}});
    timeout.step();
    require(timeout.world().carcasses.empty() && timeout.last_scavenges().empty(),
            "A carcass expires before consumption at its deadline");

    Agent prey = fixture_agent(4, Species::schooling_fish, {318, 240});
    prey.health = 5.0F;
    Simulation killed(World{{1000, 900}, {leader, follower, prey}});
    require(killed.order_attack(prey.id), "Prey order must be valid");
    killed.step();
    require(!killed.find_agent(prey.id) && killed.world().carcasses.size() == 1 &&
                killed.last_scavenges().empty() && killed.attack_target() == 0 &&
                near(killed.world().carcasses[0].energy, 12.0 + prey.body_size * 3.0),
            "One live kill generates one budget and clears the stable target; feeding begins next tick");
    killed.step();
    require(!killed.last_scavenges().empty() && killed.world().carcasses.size() <= 1,
            "Following ticks may debit, but never recreate, the resource");
}

void forage_reservations() {
    const Agent leader = fixture_agent(1, Species::reef_swimmer, {500, 260});
    const Agent scout = fixture_agent(2, Species::reef_swimmer, {470, 260});
    const Agent second = fixture_agent(3, Species::reef_swimmer, {470, 266});
    const Food west{{419, 255}};
    const Food east{{535, 265}};
    const World world{{900, 900}, {leader, scout, second}, {west, east}};
    Simulation spread(world);
    spread.step();
    const auto first = spread.find_agent(2)->food_target;
    const auto other = spread.find_agent(3)->food_target;
    require(first && other && first->slot != other->slot, "Soft reservations must spread a group across nearby food");

    World invalid = world;
    invalid.agents[1].food_target = FoodTarget{0, 1};
    invalid.food[0].cooldown_ticks = 150;
    Simulation reselect(std::move(invalid));
    reselect.step();
    const auto reassigned = reselect.find_agent(2)->food_target;
    require(reassigned && reassigned->slot == 1 && reselect.world().valid_food_target(*reassigned),
            "Inactive targets must be released and replaced");
    reselect.step(PlayerInput{leader.position, false, true});
    require(!reselect.find_agent(2)->food_target && !reselect.find_agent(3)->food_target,
            "Regroup must clear foraging reservations");

    Agent earlier = scout;
    Agent later = second;
    earlier.position = later.position = {500, 300};
    const Food west_tie{{430, 300}};
    const Food east_tie{{570, 300}};
    later.food_target = FoodTarget{0, 1};
    Simulation ordered(World{{900, 900}, {later, earlier, leader}, {west_tie, east_tie}});
    ordered.step();
    require(ordered.find_agent(2)->food_target == FoodTarget{1, 1} &&
                ordered.find_agent(3)->food_target == FoodTarget{0, 1},
            "Earlier IDs must see later IDs' old reservations; later IDs must see earlier IDs' new reservations");

    Agent manual = leader;
    manual.food_target = FoodTarget{0, 1};
    later.food_target = FoodTarget{0, 2};  // The slot is active but has a different generation.
    Simulation released(World{{900, 900}, {later, manual, earlier}, {west_tie, east_tie}});
    released.step();
    require(!released.leader()->food_target && released.find_agent(2)->food_target == FoodTarget{0, 1} &&
                released.find_agent(3)->food_target == FoodTarget{1, 1},
            "A manual leader must release its old reservation and stale generations must not affect the ordered score");
}

void shared_evolution() {
    Agent fragile = fixture_agent(1, Species::reef_swimmer, {200.0F, 180.0F});
    fragile.energy = 0.05F;
    const Agent collector = fixture_agent(2, Species::reef_swimmer, {340.0F, 180.0F});
    Simulation colony(World{{1200.0F, 1000.0F}, {fragile, collector},
                            std::vector<Food>(8, Food{collector.position})});
    colony.set_reproduction_enabled(false);
    colony.step();
    require(colony.evolution_points() == 8 && colony.evolution_options().size() == 3,
            "A follower's feeding must award shared points once");
    const World paused_state = colony.world();
    colony.step(Vec2{550.0F, 180.0F});
    require(colony.tick() == 1 && colony.world() == paused_state, "Evolution must freeze the simulation");
    require(!colony.choose_upgrade(Upgrade::defense), "An unavailable upgrade must be rejected");
    require(colony.evolution_options().front() == Upgrade::mobility
                && colony.choose_upgrade(Upgrade::metabolism) && colony.evolution_points() == 4,
            "The first deterministic offer must charge exactly four points");
    require(colony.evolution_options().front() == Upgrade::reproduction
                && colony.choose_upgrade(Upgrade::depth_adaptation) && colony.evolution_options().empty(),
            "The second offer must have three different choices");
    colony.step();
    require(controlled(colony).id == 2 && near(colony.effects_for(controlled(colony)).metabolism, 0.72),
            "Upgrades must survive leader succession");
    colony.set_reproduction_enabled(true);
    colony.step();
    require(colony.population() == 2, "The evolved parent must be able to reproduce");
    const auto newborn = colony.world().agents.back();
    colony.step();
    require(near(newborn.energy - colony.world().agents.back().energy, 2.4 * 0.72 / 60.0),
            "A newborn must actually consume energy at the upgraded rate");

    const Agent deep = fixture_agent(1, Species::reef_swimmer, {500.0F, 850.0F});
    const World deep_world{{3000.0F, 1000.0F}, {deep}, std::vector<Food>(8, Food{deep.position})};
    Simulation mobile(deep_world);
    mobile.set_reproduction_enabled(false);
    mobile.step();
    require(mobile.choose_upgrade(Upgrade::mobility) && mobile.choose_upgrade(Upgrade::reproduction),
            "Mobility and fertility must be selectable on another run");
    mobile.step(Vec2{980.0F, 850.0F});
    require(controlled(mobile).velocity.x > 520.0F / 60.0F, "Mobility must raise actual acceleration");
    mobile.set_reproduction_enabled(true);
    const float before = controlled(mobile).energy;
    mobile.step();
    require(mobile.population() == 2 && near(before - controlled(mobile).energy,
                30.0 + (2.4 + depth_stress(Species::reef_swimmer, 0.85F)) / 60.0),
            "Fertility must debit the upgraded energy cost");

    Simulation adapted(deep_world);
    adapted.set_reproduction_enabled(false);
    adapted.step();
    choose_survival_upgrades(adapted);
    adapted.step();
    require(near(100.0F - controlled(adapted).energy,
                 (2.4 * 0.72 + depth_stress(Species::reef_swimmer, 0.85F) * 0.45) / 60.0),
             "Depth adaptation must change the actual deep-water energy loss");

    const Agent scout = fixture_agent(2, Species::reef_swimmer, {430, 180});
    const Agent guide = fixture_agent(1, Species::reef_swimmer, {550, 180});
    World scouting{{1300, 1000}, {guide, scout}, std::vector<Food>(8, Food{guide.position})};
    scouting.food.push_back({{690, 180}});
    Simulation ordinary(scouting);
    Simulation perceptive(scouting);
    for (Simulation* run : {&ordinary, &perceptive}) {
        run->set_reproduction_enabled(false);
        run->step();
    }
    require(ordinary.choose_upgrade(Upgrade::metabolism) && ordinary.choose_upgrade(Upgrade::depth_adaptation) &&
                perceptive.choose_upgrade(Upgrade::perception) && perceptive.choose_upgrade(Upgrade::depth_adaptation),
            "Perception must be available in the first tier");
    ordinary.step(guide.position);
    perceptive.step(guide.position);
    require(!ordinary.find_agent(2)->food_target && perceptive.find_agent(2)->food_target == FoodTarget{8, 1},
            "Perception must let a follower pursue food beyond the base sensing distance");

    Agent hunter = fixture_agent(4, Species::hunter, {635, 180});
    hunter.colony = hunter_colony;
    hunter.facing = {-1, 0};
    const World threatened{{1300, 1000}, {guide, hunter}, std::vector<Food>(8, Food{guide.position})};
    const auto damage_taken = [&](Upgrade upgrade) {
        Simulation run(threatened);
        run.set_reproduction_enabled(false);
        run.step();
        require(run.choose_upgrade(Upgrade::metabolism) && run.choose_upgrade(upgrade), "Defense must be selectable");
        for (int tick = 0; tick < 90; ++tick) {
            run.step(hunter.position);
            for (const auto& bite : run.last_bites()) {
                if (bite.victim == guide.id) return bite.damage;
            }
        }
        throw std::runtime_error("Defense fixture requires a real bite");
    };
    require(near(damage_taken(Upgrade::defense), damage_taken(Upgrade::depth_adaptation) * 0.75),
            "Defense must reduce actual bite damage by 25 percent");
}

void colony_controls() {
    const Agent leader = fixture_agent(1, Species::reef_swimmer, {550.0F, 250.0F});
    const Agent follower = fixture_agent(2, Species::reef_swimmer, {460.0F, 250.0F});
    const World world{{1400.0F, 1000.0F}, {leader, follower}, {{{270.0F, 250.0F}}}};
    Simulation foraging(world);
    Simulation regrouped(world);
    foraging.step(PlayerInput{leader.position, false, false});
    regrouped.step(PlayerInput{leader.position, false, true});
    require(foraging.world().agents[1].behavior == Behavior::forage && foraging.world().agents[1].velocity.x < 0.0F,
            "Foraging should seek food outside the ordinary perception radius");
    require(regrouped.regrouping() && regrouped.world().agents[1].behavior == Behavior::regroup
                && regrouped.world().agents[1].velocity.x > 0.0F, "Regroup should override food and pull members inward");
    regrouped.step(PlayerInput{leader.position, false, false});
    require(!regrouped.regrouping() && regrouped.world().agents[1].behavior == Behavior::forage,
            "Releasing regroup must restore autonomous foraging");

    Agent hunter = fixture_agent(3, Species::hunter, {500.0F, 250.0F});
    hunter.colony = hunter_colony;
    Simulation threatened(World{{1400.0F, 1000.0F}, {leader, follower, hunter}});
    threatened.step(PlayerInput{leader.position, false, true});
    require(threatened.world().agents[1].behavior == Behavior::flee && threatened.world().agents[1].velocity.x < 0.0F,
            "Escaping a threat must take priority over regroup");

    Agent moving_leader = leader;
    Agent trailing = follower;
    moving_leader.velocity = trailing.velocity = {230.0F, 0.0F};
    trailing.position.x = 250.0F;
    Simulation catching_up(World{{2400, 1000}, {moving_leader, trailing}});
    for (int tick = 0; tick < 60; ++tick) {
        catching_up.step(PlayerInput{Vec2{1800.0F, 250.0F}, false, true});
    }
    const Agent& caught_up = catching_up.world().agents[1];
    require(controlled(catching_up).position.x - caught_up.position.x < 270.0F &&
            caught_up.velocity.x <= 230.0F * 1.22F && caught_up.energy < controlled(catching_up).energy,
            "A regrouping laggard must close the gap at a bounded speed and pay for the effort");

    const Vec2 target{1200.0F, 250.0F};
    Simulation burst(World{{1400.0F, 1000.0F}, {leader}});
    Simulation normal(World{{1400.0F, 1000.0F}, {leader}});
    burst.step(PlayerInput{target, true, false});
    normal.step(target);
    require(burst.boosting() && controlled(burst).velocity.x > controlled(normal).velocity.x
                && near(controlled(normal).energy - controlled(burst).energy, 7.0),
            "The boost must accelerate the leader and debit seven energy once");
    for (int tick = 1; tick < 20; ++tick) {
        burst.step(PlayerInput{target, true, false});
        normal.step(target);
    }
    require(!burst.boosting() && near(controlled(normal).energy - controlled(burst).energy, 7.0),
            "The burst must end and presses during the cooldown must not spend energy");
    require(controlled(burst).velocity.x <= species_parameters(leader.species).max_speed + 0.001,
            "Normal speed limit must return after a burst");

    Agent exhausted = leader;
    exhausted.energy = 6.0F;
    Simulation low_energy(World{{1400.0F, 1000.0F}, {exhausted}});
    low_energy.step(PlayerInput{target, true, false});
    require(!low_energy.boosting() && !low_energy.game_over(), "An unaffordable boost must be rejected");
}

void deep_survival() {
    Agent leader = fixture_agent(1, Species::reef_swimmer, {600.0F, 768.0F});
    leader.energy = 100.0F;
    Agent second = leader;
    second.id = 2;
    second.position.x -= 48.0F;
    Agent third = leader;
    third.id = 3;
    third.position.x += 48.0F;
    const World world{{1200.0F, 1000.0F}, {leader, second, third}};
    const PlayerInput stay{leader.position, false, true};
    Simulation simulation(world);
    for (std::uint32_t tick = 1; tick < Simulation::survival_ticks; ++tick) {
        simulation.step(stay);
    }
    require(simulation.progress().midnight_ticks == Simulation::survival_ticks - 1
                && !simulation.progress().reached(Milestone::deep_survival), "A short stay cannot win");
    simulation.step(stay);
    require(simulation.progress().reached(Milestone::midnight)
                && simulation.progress().reached(Milestone::deep_survival), "A viable 12-second stay must win");
    const auto won_at = simulation.tick();
    for (int tick = 0; tick < 140; ++tick) {
        simulation.step(PlayerInput{Vec2{600.0F, 480.0F}, false, true});
    }
    require(simulation.tick() > won_at && simulation.progress().reached(Milestone::deep_survival)
                && simulation.progress().reached(Milestone::twilight), "Victory must persist after leaving Midnight");

    Simulation reset(world);
    for (int tick = 0; tick < 100; ++tick) {
        reset.step(stay);
    }
    require(reset.progress().midnight_ticks == 100, "Viable time must accumulate");
    for (int tick = 0; tick < 130; ++tick) {
        reset.step(PlayerInput{Vec2{600.0F, 480.0F}, false, true});
    }
    require(reset.progress().midnight_ticks == 0 && !reset.progress().reached(Milestone::deep_survival),
            "Leaving Midnight must reset unfinished progress");

    third.energy = 20.0F;
    Simulation insufficient(World{{1200.0F, 1000.0F}, {leader, second, third}});
    insufficient.step(stay);
    require(insufficient.population() == 3 && insufficient.progress().midnight_ticks == 0,
            "Low-energy members must not qualify solely by being alive");
    Simulation solo(World{{1200.0F, 1000.0F}, {leader}});
    solo.step(stay);
    require(solo.progress().midnight_ticks == 0, "A solo leader cannot satisfy the colony goal");
}

struct TestCase {
    std::string_view name;
    void (*run)();
};

constexpr TestCase cases[]{
    {"simulation_tick", simulation_tick},
    {"vector_math", vector_math},
    {"seeded_world", seeded_world},
    {"seeded_sampling", seeded_sampling},
    {"world_bounds", world_bounds},
    {"player_movement", player_movement},
    {"brute_force_neighbors", brute_force_neighbors},
    {"boids_separation", boids_separation},
    {"boids_alignment", boids_alignment},
    {"boids_cohesion", boids_cohesion},
    {"schooling_tick", schooling_tick},
    {"feeding_growth", feeding_growth},
    {"feeding_contention", feeding_contention},
    {"food_regeneration", food_regeneration},
    {"long_running_world", long_running_world},
    {"colony_lifecycle", colony_lifecycle},
    {"leader_succession", leader_succession},
    {"ocean_zones", ocean_zones},
    {"hunting_and_fleeing", hunting_and_fleeing},
    {"predation_contention", predation_contention},
    {"shared_evolution", shared_evolution},
    {"colony_controls", colony_controls},
    {"deep_survival", deep_survival},
    {"bite_geometry", bite_geometry},
    {"cooperative_combat", cooperative_combat},
    {"interaction_feedback", interaction_feedback},
    {"shared_resources", shared_resources},
    {"forage_reservations", forage_reservations},
};

}  // namespace

int main(int argc, char** argv) {
    bool matched = false;
    for (const auto& test : cases) {
        if (argc != 1 && test.name != argv[1]) {
            continue;
        }
        matched = true;
        try {
            test.run();
            std::cout << test.name << " passed\n";
        } catch (const std::exception& error) {
            std::cerr << test.name << ": " << error.what() << '\n';
            return EXIT_FAILURE;
        }
    }
    return matched ? EXIT_SUCCESS : EXIT_FAILURE;
}
