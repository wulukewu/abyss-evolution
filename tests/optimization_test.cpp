#include "abyss/boids.hpp"
#include "thread_pool.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>

namespace {
using namespace abyss;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

Agent agent(AgentId id, Vec2 position, Species species = Species::schooling_fish,
            ColonyId colony = schooling_colony) {
    const auto& traits = species_parameters(species);
    Agent value{id, species, position, {}, traits.initial_energy, traits.initial_size};
    value.colony = colony;
    return value;
}

void grid_edges() {
    const auto a = agent(1, {128, 128});
    std::vector<Agent> agents{a, agent(2, {256, 128}), agent(3, {0, 128}), agent(4, {128, 128}),
        agent(5, {128, 128}, Species::hunter), agent(6, {128, 128}, a.species, hunter_colony),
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

void full_equivalence() {
    // The fish starts on the other side of the grid line and outside the corpse's
    // exact contact range. Plankton must grow it before the corpse is checked.
    const World growth{{384, 384},
        {agent(1, {127.5F, 72}, Species::reef_swimmer, player_colony)},
        {{{127.5F, 72}}}, false, {{9, hunter_colony, {147.5F, 72}, 3, 40}}};
    auto without_food = growth;
    without_food.food.clear();
    Simulation no_growth(without_food);
    no_growth.step();
    require(no_growth.last_scavenges().empty(), "Without growth the corpse must be out of reach");
    Simulation growth_reference(growth);
    growth_reference.step();
    require(growth_reference.last_scavenges().size() == 1, "Plankton growth must allow same-tick scavenging");
    for (const auto execution : {Execution{Backend::grid}, Execution{Backend::parallel, 128, 4}}) {
        Simulation run(growth, Simulation::default_seed, execution);
        run.step();
        compare(growth_reference, run);
    }

    Agent leader = agent(1, {510, 415}, Species::reef_swimmer, player_colony);
    leader.health = 1;
    Agent prey = agent(4, {529, 415}, Species::hunter, hunter_colony);
    prey.health = 1;
    prey.facing = {-1, 0};
    Agent successor = agent(5, {560, 415}, Species::reef_swimmer, player_colony);
    successor.food_target = FoodTarget{1, 1};
    const World fight{{900, 900},
        {leader, agent(2, {510, 430}, Species::reef_swimmer, player_colony), prey, successor},
        {{{523, 431}}, {{575, 420}, 1}, {{600, 445}}, {{533, 420}}},
        true, {{89, apex_colony, {530, 419}, 14, 65}}};
    for (unsigned workers : {0, 1, 2, 4, 8}) {
        for (float cell : {64.0F, 128.0F, 256.0F}) {
            const Execution cfg{workers ? Backend::parallel : Backend::grid, cell, workers};
            Simulation brute(fight, 1729);
            Simulation other(fight, 1729, cfg);
            require(brute.order_attack(4) && other.order_attack(4), "Fixture hunt must be accepted");
            bool bit = false, harvested = false, changed_leader = false;
            for (unsigned tick = 0; tick < 600 && !brute.game_over(); ++tick) {
                compare(brute, other);
                while (!brute.evolution_options().empty()) {
                    const auto offer = brute.evolution_options().front();
                    brute.step();
                    other.step();
                    compare(brute, other);
                    require(brute.choose_upgrade(offer) && other.choose_upgrade(offer), "Fixture upgrade");
                }
                const PlayerInput input{Vec2{530.0F + static_cast<float>(tick % 89), 422}, tick % 59 == 2,
                                        tick % 137 > 123};
                brute.step(input);
                TickProfile detail;
                other.step(input, &detail);
                compare(brute, other);
                bit |= !brute.last_bites().empty();
                harvested |= !brute.last_scavenges().empty();
                changed_leader |= brute.leader() && brute.leader()->id != leader.id;
            }
            require(bit && harvested && changed_leader, "Fixture must exercise damage, consumption and succession");
        }
    }
    // Exercise native seeded respawns and moving uniform, clustered and initially single-cell worlds.
    for (unsigned scenario = 0; scenario < 4; ++scenario) {
        std::optional<World> fixture;
        if (scenario != 0) {
            fixture.emplace(World{{2400, 1800}, {agent(1, {460, 420}, Species::reef_swimmer, player_colony)}});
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
        for (unsigned tick = 0; tick < 650 && !brute.game_over(); ++tick) {
            while (!brute.evolution_options().empty()) {
                const auto offer = brute.evolution_options().front();
                require(brute.choose_upgrade(offer) && grid.choose_upgrade(offer) && pool.choose_upgrade(offer), "Upgrade");
            }
            const PlayerInput input{Vec2{500 + static_cast<float>(tick % 32), 420}, false, tick % 99 < 5};
            brute.step(input);
            grid.step(input);
            pool.step(input);
            compare(brute, grid);
            compare(brute, pool);
        }
    }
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
    if (argc != 2) return 2;
    const std::string_view mode(argv[1]);
    if (mode == "grid") grid_edges();
    else if (mode == "equivalence") full_equivalence();
    else if (mode == "pool") pool_lifecycle();
    else return 2;
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
