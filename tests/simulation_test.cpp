#include "abyss/simulation.hpp"

#include <algorithm>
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
    return {id, species, position, velocity, parameters.initial_energy, parameters.initial_size};
}

void simulation_tick() {
    Simulation simulation;
    for (std::uint64_t expected_tick = 1; expected_tick <= 120; ++expected_tick) {
        simulation.step();
        require(simulation.tick() == expected_tick, "A step must advance exactly one tick");
    }
    require(Simulation{}.tick() == 0, "A fresh simulation must start at tick zero");

    Simulation moving(World{{200.0F, 200.0F}, {
        fixture_agent(1, Species::player, {50.0F, 50.0F}, {60.0F, 0.0F}),
    }});
    moving.step();
    require(near(moving.player().position.x, 51.0), "Velocity must be integrated at 1/60 s");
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
    Simulation reversed(std::move(reversed_world));
    for (int step = 0; step < 300; ++step) {
        const Vec2 aim{static_cast<float>((step * 53) % 2400), static_cast<float>((step * 37) % 1500)};
        first.step(aim);
        replay.step(aim);
        reversed.step(aim);
    }
    require(first.world() == replay.world(), "A fixed number of ticks must replay identically");
    require(first.world() == reversed.world(), "Initial storage order must not change agent state");

    AgentId previous_id = 0;
    for (const Agent& agent : first.world().agents) {
        require(agent.id > previous_id, "Agents must keep unique ordered IDs");
        previous_id = agent.id;
    }
}

void world_bounds() {
    const Agent player = fixture_agent(1, Species::player, {20.0F, 5.0F}, {120.0F, 60.0F});
    const Agent fish = fixture_agent(2, Species::schooling_fish, {0.0F, 19.5F}, {-60.0F, 100.0F});
    Simulation simulation(World{{20.0F, 20.0F}, {player, fish}});
    simulation.step();

    require(simulation.player().position == Vec2{20.0F, 6.0F}, "Player must slide along the right wall");
    require(simulation.player().velocity == Vec2{0.0F, 60.0F}, "Wall must cancel outward velocity only");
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
        fixture_agent(1, Species::player, {5000.0F, 5000.0F}),
    }});
    const auto& parameters = species_parameters(Species::player);
    const Vec2 right{9000.0F, 5000.0F};
    const Vec2 left{1000.0F, 5000.0F};
    simulation.step(simulation.player().position + Vec2{1.0F, -1.0F});
    require(simulation.player().velocity == Vec2{}, "A pointer near the player must not cause jitter");

    for (int step = 0; step < 180; ++step) {
        const Vec2 previous_velocity = simulation.player().velocity;
        simulation.step(right);
        const Vec2 velocity = simulation.player().velocity;
        require(std::sqrt(length_squared(velocity - previous_velocity)) <=
                    parameters.max_acceleration * Simulation::step_seconds + 0.001,
                "Player acceleration must stay within its limit");
        require(std::sqrt(length_squared(velocity)) <= parameters.max_speed + 0.001,
                "Player speed must stay within its limit");
    }
    require(simulation.player().position.x > 5400.0F, "Player must move toward the pointer");
    require(near(simulation.player().velocity.x, parameters.max_speed), "Player should approach cruise speed");

    simulation.step(left);
    require(simulation.player().velocity.x > 0.0F, "Opposite input must not reverse velocity instantly");
    for (int step = 0; step < 120; ++step) {
        simulation.step(left);
    }
    require(simulation.player().velocity.x < 0.0F && simulation.player().facing.x < 0.0F,
            "Sustained opposite input must turn the player");
    for (int step = 0; step < 180; ++step) {
        simulation.step(simulation.player().position);
    }
    require(length_squared(simulation.player().velocity) < 0.001, "Aiming at the center must brake smoothly");
    simulation.step(Vec2{std::numeric_limits<float>::infinity(), 0.0F});
    require(is_finite(simulation.player().position), "Nonfinite input must not poison player state");
}

struct TestCase {
    std::string_view name;
    void (*run)();
};

constexpr TestCase cases[]{
    {"simulation_tick", simulation_tick},
    {"vector_math", vector_math},
    {"seeded_world", seeded_world},
    {"world_bounds", world_bounds},
    {"player_movement", player_movement},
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
