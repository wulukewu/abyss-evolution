#include "abyss/boids.hpp"
#include "thread_pool.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>

namespace {
using namespace abyss;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

Agent agent(AgentId id, Vec2 position, Species species = Species::shoal) {
    return {id, species, position, {}, species_parameters(species).size};
}

void grid_edges() {
    const auto a = agent(1, {128, 128});
    std::vector<Agent> agents{a, agent(2, {256, 128}), agent(3, {0, 128}), agent(4, {128, 128}),
        agent(5, {128, 128}, Species::shallow_hunter), agent(6, {128, 128}, Species::lanternfish),
        agent(7, {384, 384}), agent(8, {127.99999F, 129})};
    std::vector<std::size_t> scratch, expected, actual;
    for (float cell : {1.0F, 87.0F, 128.0F, 192.0F, 400.0F}) {
        SpatialGrid grid;
        grid.configure({384, 384}, cell);
        grid.rebuild(std::vector<Agent>{});
        require(grid.query(a.position, 100, scratch).count == 0, "Empty grid must return no candidates");
        grid.rebuild(std::vector<Agent>{a});
        require(grid.query(a.position, 0, scratch).count == 1, "Singleton must be found at radius zero");
        grid.rebuild(agents);
        require(grid.query(a.position, std::numeric_limits<double>::max(), scratch).count == agents.size(),
                "Radius outside the float range scans all candidates without narrowing");
        for (float radius : {0.0F, 1.0F, 127.99999F, 128.0F, 215.0F, 1000.0F}) {
            for (const auto& subject : agents) {
                const auto nearby = grid.query(subject.position, radius, scratch);
                for (std::size_t i = 1; i < nearby.count; ++i) {
                    require(nearby[i-1] < nearby[i], "Candidates must be unique and ordered");
                }
                find_neighbors_brute_force(agents, subject, radius, expected);
                find_neighbors(agents, subject, radius, nearby, actual);
                require(actual == expected, "Grid and brute force must find identical compatible neighbors");
            }
        }
        auto updated = agents;
        updated.erase(updated.begin() + 2);
        updated[0].position = {384, 384};
        updated.push_back(agent(9, {384, 384}));
        grid.rebuild(updated);
        find_neighbors_brute_force(updated, updated[0], 0, expected);
        find_neighbors(updated, updated[0], 0, grid.query(updated[0].position, 0, scratch), actual);
        require(actual == expected && actual.size() == 2, "Last cell must reflect movement, erasure and insertion");
    }
}

void compare(Simulation& brute, Simulation& other) {
    if (!brute.same_state(other) || brute.digest() != other.digest()) {
        throw std::runtime_error("Exact committed state differs at tick " + std::to_string(brute.tick()));
    }
}

void full_equivalence(unsigned formal_ticks) {
    // A grid cell may include a fish outside the short shrimp perception range.
    const World fringe{{900, 900}, {agent(1, {300, 386}, Species::player),
        agent(2, {300, 300}, Species::shrimp)}};
    Simulation fringe_brute(fringe);
    Simulation fringe_grid(fringe, Simulation::default_seed, {Backend::grid, 256});
    fringe_brute.step();
    fringe_grid.step();
    compare(fringe_brute, fringe_grid);
    require(fringe_grid.find_agent(2)->motion != Motion::fleeing, "Reject threats beyond species perception");

    // Overlap across a grid line, simultaneous bites, regeneration and pause.
    Agent prey = agent(7, {146, 125}, Species::lanternfish);
    prey.body_size = 15;
    prey.wild_health = 0.55F;
    World fight{{900, 900}, {agent(1, {127, 122}, Species::player),
        agent(2, {127, 128}, Species::player), prey,
        agent(9, {780, 790}, Species::shallow_hunter),
        agent(10, {810, 790}, Species::shoal)}};
    fight.food.resize(90, {{127, 126}});
    fight.food.push_back({{600, 445}, 1});
    for (unsigned workers : {0, 1, 2, 4, 8}) {
        for (float cell : {64.0F, 128.0F, 256.0F}) {
            const Execution cfg{workers ? Backend::parallel : Backend::grid, cell, workers};
            Simulation brute(fight, 1729);
            Simulation other(fight, 1729, cfg);
            bool swarmed = false, fed = false, evolved = false;
            for (unsigned tick = 0; tick < 600 && !brute.game_over(); ++tick) {
                compare(brute, other);
                while (!brute.evolution_options().empty()) {
                    const auto offer = brute.evolution_options().front();
                    brute.step();
                    other.step();
                    compare(brute, other);
                    require(brute.choose_upgrade(offer) && other.choose_upgrade(offer), "Fixture upgrade");
                    evolved = true;
                }
                const PlayerInput input{Vec2{147.0F + static_cast<float>(tick % 89), 125}, tick % 59 == 2};
                brute.step(input);
                TickProfile detail;
                other.step(input, &detail);
                compare(brute, other);
                swarmed |= brute.progress().reached(Milestone::first_swarm);
                fed |= !brute.last_meals().empty();
            }
            require(swarmed && fed && evolved, "Fixture must exercise simultaneous damage, meals and evolution");
        }
    }
    // Exercise native seeded respawns and moving uniform, clustered and initially single-cell worlds.
    for (unsigned scenario = 0; scenario < 4; ++scenario) {
        std::optional<World> fixture;
        if (scenario != 0) {
            fixture.emplace(World{{2400, 1800}, {agent(1, {460, 420}, Species::player)}});
            std::mt19937 random(2718);
            const auto position = [&]() -> Vec2 {
                const float x = static_cast<float>(random() % 1000) / 1000;
                const float y = static_cast<float>(random() % 1000) / 1000;
                if (scenario == 1) return {2400*x, 1800*y};
                if (scenario == 2) return {300 + (x < 0.5F ? 400 : 1720) * x, 200 + 300*y};
                return {420 + 30*x, 400 + 30*y};
            };
            for (AgentId id = 2; id <= 38; ++id) fixture->agents.push_back(agent(id, position()));
            for (int i = 0; i < 75; ++i) fixture->food.push_back({position()});
        }
        const auto create = [&](Execution execution) {
            return fixture ? Simulation(*fixture, 2718, execution) : Simulation(2718, execution);
        };
        auto brute = create({});
        auto grid = create({Backend::grid});
        auto pool = create({Backend::parallel, 128, 4});
        const unsigned ticks = fixture ? 650 : formal_ticks;
        for (unsigned tick = 0; tick < ticks && !brute.game_over(); ++tick) {
            while (!brute.evolution_options().empty()) {
                const auto offer = brute.evolution_options().front();
                require(brute.choose_upgrade(offer) && grid.choose_upgrade(offer) && pool.choose_upgrade(offer), "Upgrade");
            }
            const PlayerInput input{fixture ? Vec2{500 + static_cast<float>(tick % 32), 420}
                                            : Vec2{1240 + static_cast<float>(tick % 92), 440},
                                    tick % 99 < 5};
            brute.step(input);
            grid.step(input);
            pool.step(input);
            compare(brute, grid);
            compare(brute, pool);
        }
        require(brute.tick() == ticks, "Each distribution must reach all comparison ticks");
    }
    std::cout << "Full-ocean exact comparison: " << formal_ticks << " ticks\n";
}

void switch_execution() {
    World world{{1200, 900}, {agent(1, {127, 126}, Species::player),
        agent(2, {128, 126}, Species::player), agent(3, {600, 125}, Species::shallow_hunter)}};
    world.food.resize(90, {{127, 126}});
    Simulation oracle(world, 73);
    Simulation switched(world, 73);
    constexpr Execution backends[] = {{Backend::grid, 256}, {Backend::parallel, 64, 2},
        {Backend::parallel, 128, 4}, {Backend::brute}};
    bool evolved = false;
    for (unsigned tick = 0; tick < 300; ++tick) {
        if (tick % 17 == 0 || !oracle.evolution_options().empty()) {
            switched.set_execution(backends[(tick / 17) % std::size(backends)]);
            compare(oracle, switched);
        }
        if (!oracle.evolution_options().empty()) {
            const auto choice = oracle.evolution_options().front();
            require(oracle.choose_upgrade(choice) && switched.choose_upgrade(choice), "Retain pending evolution");
            evolved = true;
        }
        const PlayerInput input{Vec2{140.0F + static_cast<float>(tick % 59), 125}, tick % 37 < 5, tick % 45 < 12};
        oracle.step(input);
        switched.step(input);
        compare(oracle, switched);
    }
    require(evolved && switched.tick() == 300, "Switch fixture must evolve and reach all ticks");
    const auto before = switched.execution();
    try {
        switched.set_execution({Backend::parallel, 128, 65});
        throw std::runtime_error("Invalid execution accepted");
    } catch (const std::invalid_argument&) {
        require(switched.execution().backend == before.backend && switched.execution().workers == before.workers,
                "Failed switch must retain execution");
        compare(oracle, switched);
    }
    switched.step();
    oracle.step();
    compare(oracle, switched);
}

void pool_lifecycle() {
    for (auto workers : {1u, 2u, 4u, 8u}) {
        for (int cycle = 0; cycle < 3; ++cycle) {
            ThreadPool pool(workers);
            pool.run(0, [](auto, auto, auto) { throw std::runtime_error("Empty batch executed"); });
            for (auto count : {1u, 3u, 61u, 128u, 5u}) {
                std::vector<unsigned> visits(count);
                pool.run(count, [&](auto, auto begin, auto end) {
                    for (auto i = begin; i < end; ++i) ++visits[i];
                });
                require(std::ranges::all_of(visits, [](unsigned n) { return n == 1; }), "Each job must execute exactly once");
            }
            bool error = false;
            try {
                pool.run(31, [](std::size_t worker, auto, auto) {
                    if (worker == 0) throw std::invalid_argument("worker failure");
                });
            } catch (const std::invalid_argument&) {
                error = true;
            }
            require(error, "Worker error must reach the caller after the barrier");
            unsigned value = 0;
            pool.run(1, [&](auto, auto, auto) { value = 1; });
            require(value == 1, "Pool should remain usable after failure");
        }
    }
}
}

int main(int argc, char** argv) try {
    if (argc < 2 || argc > 3) return 2;
    const std::string_view mode(argv[1]);
    if (argc == 3 && (mode != "equivalence" || std::string_view(argv[2]) != "--tsan-prefix")) return 2;
    if (mode == "grid") grid_edges();
    else if (mode == "equivalence") {
        full_equivalence(argc == 3 ? 120 : 650);
    }
    else if (mode == "pool") pool_lifecycle();
    else if (mode == "switch") switch_execution();
    else return 2;
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
