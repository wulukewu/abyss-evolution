#include "abyss/boids.hpp"
#include "abyss/basin.hpp"
#include "abyss/portable_math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {
using namespace abyss;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void near(double actual, double expected, const char* message) {
    require(std::abs(actual - expected) < 0.001, message);
}

Agent fish(AgentId id, Vec2 position, Species species = Species::player, float size = 0) {
    return {id, species, position, {}, size > 0 ? size : species_parameters(species).size};
}

World fixture(std::vector<Agent> agents = {fish(1, {300, 200})}) {
    return {{900, 900}, std::move(agents)};
}

void advance(Simulation& simulation, unsigned count, PlayerInput input = {}) {
    for (unsigned i = 0; i < count; ++i) simulation.step(input);
}

void invariants(const Simulation& simulation) {
    AgentId previous = 0;
    std::size_t players = 0, bosses = 0;
    const auto& world = simulation.world();
    for (const auto& agent : world.agents) {
        require(agent.id > previous, "IDs must be unique and sorted");
        previous = agent.id;
        require(is_finite(agent.position) && is_finite(agent.velocity) && is_finite(agent.facing), "Finite pose");
        require(agent.position.x >= 0 && agent.position.y >= 0 && agent.position.x <= world.size.x &&
            agent.position.y <= world.size.y, "Committed positions are inside the world");
        require(std::isfinite(agent.body_size) && agent.body_size > 0, "Finite positive size");
        if (agent.player()) {
            ++players;
            require(agent.body_size == simulation.body_size() && !agent.wild_health, "School shares size and no HP");
        } else {
            require(agent.wild_health && std::isfinite(*agent.wild_health) && *agent.wild_health > 0, "Live wild HP");
            bosses += agent.species == Species::leviathan;
        }
    }
    require(players == simulation.population() && players <= Simulation::player_limit &&
            bosses <= (simulation.won() ? Simulation::leviathan_limit : 1), "Population");
    require(simulation.breeding() >= 0 && simulation.breeding() <= Simulation::breeding_goal, "Breeding range");
    require(std::isfinite(simulation.growth()) && simulation.growth() >= 0, "Growth range");
    for (const auto& food : world.food) require(is_finite(food.position), "Finite plankton position");
}

void simulation_tick() {
    Simulation run(fixture());
    require(run.tick() == 0 && run.population() == 1, "Initial state");
    run.step();
    require(run.tick() == 1 && run.population() == 1, "Fixed tick");
    require(run.breeding() == 0, "Breeding starts empty and does not change on its own");
}

void vector_math() {
    near(length_squared({3, 4}), 25, "Squared length");
    require(normalized({}) == Vec2{}, "Zero normalization");
    near(length_squared(normalized({3, 4})), 1, "Unit vector");
    require(limited({3, 4}, 10) == Vec2{3, 4}, "No unnecessary limiting");
    near(length_squared(limited({3, 4}, 2)), 4, "Bounded vector");
}

void portable_trigonometry() {
    double sine_error = 0, cosine_error = 0, angle_error = 0;
    for (int i = -65'536; i <= 65'536; ++i) {
        const double radians = i / 512.0;
        const auto pair = portable_math::sin_cos(radians);
        sine_error = std::max(sine_error, std::abs(pair.sin - std::sin(radians)));
        cosine_error = std::max(cosine_error, std::abs(pair.cos - std::cos(radians)));
        const double ratio = i / 65'536.0;
        for (const double axis : {-1.0, 1.0}) {
            angle_error = std::max({angle_error,
                std::abs(portable_math::atan2(ratio, axis) - std::atan2(ratio, axis)),
                std::abs(portable_math::atan2(axis, ratio) - std::atan2(axis, ratio))});
        }
    }
    const auto negative_zero = portable_math::sin_cos(-0.0);
    require(negative_zero.sin == 0 && std::signbit(negative_zero.sin) && negative_zero.cos == 1,
            "Sine keeps the sign of zero");
    for (const double y : {-0.0, 0.0, -1.0, 1.0}) {
        for (const double x : {-0.0, 0.0, -1.0, 1.0}) {
            const double angle = portable_math::atan2(y, x);
            const double expected = std::atan2(y, x);
            require(std::abs(angle - expected) < 1e-15 && std::signbit(angle) == std::signbit(expected),
                    "atan2 agrees at the axes and in each quadrant");
        }
    }
    std::cout << "maximum_absolute_error sin=" << sine_error << " cos=" << cosine_error
              << " atan2=" << angle_error << '\n';
    require(std::max({sine_error, cosine_error, angle_error}) < 1e-15,
            "Portable trigonometry must be accurate far below binary32 precision");
}

void world_bounds() {
    auto edge = fish(1, {899, 220});
    edge.velocity = {214, 80};
    Simulation run(fixture({edge}));
    run.step({Vec2{900, 900}});
    require(run.find_agent(1)->position.x == 900 && run.find_agent(1)->velocity.x == 0 &&
            run.find_agent(1)->velocity.y > 0, "Wall removes outward velocity only");
    run.step({Vec2{std::numeric_limits<float>::infinity(), 0}});
    invariants(run);
    auto invalid = fixture();
    invalid.food.push_back({{std::numeric_limits<float>::quiet_NaN(), 0}});
    try {
        Simulation invalid_run(std::move(invalid), 1, {Backend::grid});
    } catch (const std::invalid_argument&) {
        return;
    }
    require(false, "Nonfinite food coordinates must be rejected before grid indexing");
}

void player_movement() {
    Simulation run(fixture({fish(3, {300, 230}), fish(1, {280, 180}), fish(2, {330, 199})}));
    advance(run, 18, {Vec2{720, 550}});
    for (const auto& agent : run.world().agents) {
        require(agent.velocity.x > 60 && agent.velocity.y > 60, "Every fish follows the target");
    }
    advance(run, 320, {Vec2{720, 550}});
    require(length_squared(run.school_center() - Vec2{720, 550}) < 16 * 16, "School settles at target");
    for (const auto& agent : run.world().agents) {
        require(length_squared(agent.position - run.school_center()) < 40 * 40 &&
                length_squared(agent.velocity) < 50 * 50, "School stays tightly grouped and slows");
    }
}

void brute_force_neighbors() {
    const std::vector agents{fish(1, {50, 50}), fish(2, {70, 50}), fish(3, {71, 50}),
                             fish(4, {60, 50}, Species::shoal), fish(5, {40, 50})};
    std::vector<std::size_t> result;
    find_neighbors_brute_force(agents, agents[0], 20, result);
    require(result == std::vector<std::size_t>{1, 4}, "Inclusive radius, species, stable order");
}

void boids_forces_test() {
    auto a = fish(1, {300, 200});
    auto b = fish(2, {308, 200});
    b.velocity = {12, 4};
    const std::array agents{a, b};
    const std::array<std::size_t, 1> neighbor{1};
    const auto forces = boids_forces(agents, a, neighbor, 20);
    require(forces.separation.x < 0, "Separation points away");
    require(forces.alignment == b.velocity, "Alignment tracks neighbor velocity");
    require(forces.cohesion == Vec2{8, 0}, "Cohesion tracks center");
    require(boids_forces(agents, a, {}, 20).cohesion == Vec2{}, "No neighbors gives no force");
}

void schooling_tick() {
    auto world = fixture({fish(1, {100, 100}), fish(2, {500, 400}, Species::lanternfish),
        fish(3, {500, 400}, Species::lanternfish)});
    Simulation run(world);
    run.step();
    require(run.find_agent(2)->position != run.find_agent(3)->position, "Coincident wild fish separate");
    require(run.last_bites().empty(), "Wild school does not attack");
}

void foraging_tether() {
    auto world = fixture();
    world.food = {{{302, 228}}};
    Simulation near_cursor(world), far_cursor(world);
    advance(near_cursor, 45, {Vec2{300, 200}});
    advance(far_cursor, 45, {Vec2{680, 200}});
    require(!near_cursor.world().food[0].active(), "Autoforage near the cursor");
    require(far_cursor.world().food[0].active(), "Food behind the school does not override far input");
}

void feeding_contention() {
    auto world = fixture({fish(9, {300, 200}), fish(1, {300, 200})});
    world.food = {{{300, 200}}};
    Simulation run(world);
    run.step({Vec2{300, 200}});
    const auto& meals = run.last_meals();
    require(meals.size() == 1 && meals.front().eater == 1 && meals.front().prey == 0, "Tie resolved once by ID");
    near(run.breeding(), zone_parameters(Zone::sunlight).food_breeding, "One plankton fills breeding progress once");
    require(meals.front().breeding == run.breeding() && run.growth() > 0, "Plankton also grants growth");
}

void food_regeneration() {
    auto world = fixture();
    world.food = {{{300, 200}, 1}, {{720, 750}, 1}};
    Simulation run(world, 42), replay(world, 42);
    run.step();
    replay.step();
    require(run.last_meals().empty() && run.same_state(replay), "Seeded regeneration tick is not edible");
    require(run.world().food[0].active() && run.world().food[1].active(), "Slots reactivate");
    require(zone_at(run.world().depth_at(run.world().food[0].position)) == Zone::sunlight &&
            zone_at(run.world().depth_at(run.world().food[1].position)) == Zone::midnight, "Preserve resource band");
}

void exact_ratios() {
    const auto below = [](float value) { return std::nextafter(value, 0.0F); };
    const auto above = [](float value) { return std::nextafter(value, 100.0F); };
    require(food_relation(10, below(8)) == FoodRelation::swallow &&
            food_relation(10, 8) == FoodRelation::swallow &&
            food_relation(10, above(8)) == FoodRelation::swarm, "Exact .8 threshold");
    require(food_relation(10, below(16)) == FoodRelation::swarm &&
            food_relation(10, 16) == FoodRelation::danger &&
            food_relation(10, above(16)) == FoodRelation::danger, "Exact 1.6 threshold");
    Simulation run(fixture({fish(1, {300, 200}), fish(2, {318, 200}, Species::shoal, 11.2F)}));
    run.step({Vec2{330, 200}});
    require(run.last_bites().size() == 1 && run.last_meals().size() == 1, "Ratio gates actual contact");
}

void long_shot_bites() {
    require(long_shot_chance(10, std::nextafter(16.0F, 0.0F)) == 0 && long_shot_chance(10, 8) == 0,
            "Only danger-sized fish need a long shot");
    near(long_shot_chance(10, 16), .04F, "Long shot is 4% at the danger threshold");
    near(long_shot_chance(10, 32), .01F, "Long shot falls with the square of the size ratio");
    // Danger contact rolls per bite: most glance off, a few land normal swarm damage, none kill.
    unsigned landed = 0;
    for (std::uint32_t seed = 1; seed <= 1000; ++seed) {
        Simulation run(fixture({fish(1, {300, 200}), fish(2, {318, 200}, Species::shoal, 22.4F)}), seed);
        run.step({Vec2{330, 200}});
        require(run.last_meals().empty() && run.find_agent(2), "A long shot never swallows");
        for (const auto& bite : run.last_bites()) {
            require(bite.victim == 2 && !bite.lethal, "Landed long shot is a normal bite");
            near(bite.damage, run.find_agent(1)->size() * 0.022F, "Landed long shot deals swarm damage");
            ++landed;
        }
    }
    require(landed >= 20 && landed <= 65, "Long shots land near the advertised 4% rate");
    // A fish the bite can hurt is always preferred over a red-ring fish touching the same mouth.
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        auto prey = fish(9, {318, 200}, Species::lanternfish, 15);
        prey.wild_health = 100;
        Simulation run(fixture({fish(1, {300, 200}), fish(3, {318, 200}, Species::shoal, 22.4F), prey}), seed);
        run.step({Vec2{330, 200}});
        require(run.last_bites().size() == 1 && run.last_bites()[0].victim == 9, "Real prey beats a long shot");
    }
    // Landing a bite on a resting predator ends its rest; a glancing bite does not.
    bool hit = false, miss = false;
    for (std::uint32_t seed = 1; seed <= 3000 && !(hit && miss); ++seed) {
        auto hunter = fish(2, {318, 200}, Species::shallow_hunter, 23);
        hunter.sated_ticks = 120;
        Simulation run(fixture({fish(1, {300, 200}), hunter}), seed);
        run.step({Vec2{330, 200}});
        const bool bitten = !run.last_bites().empty();
        require((run.find_agent(2)->sated_ticks == 0) == bitten, "Only a landed bite provokes a resting predator");
        (bitten ? hit : miss) = true;
    }
    require(hit && miss, "Both outcomes occur across seeds");
    // The Leviathan takes long shots like any red-ring fish (its bite slots only matter for crowds).
    unsigned boss_bites = 0, control_bites = 0;
    for (std::uint32_t seed = 1; seed <= 3000; ++seed) {
        for (const auto species : {Species::leviathan, Species::gulper}) {
            auto giant = fish(2, {318, 200}, species, 110);
            giant.sated_ticks = 600;
            Simulation run(fixture({fish(1, {300, 200}), giant}), seed);
            run.step({Vec2{330, 200}});
            const auto school_bites = std::ranges::count(run.last_bites(), AgentId{1}, &BiteEvent::attacker);
            (species == Species::leviathan ? boss_bites : control_bites) += static_cast<unsigned>(school_bites);
        }
    }
    require(boss_bites > 0 && control_bites > 0 && boss_bites * 2 > control_bites && control_bites * 2 > boss_bites,
            "A lone fish lands long shots on the Leviathan at the ordinary rate");
}

void health_capacity() {
    Simulation run(Simulation::default_seed);
    std::size_t wild = 0;
    for (const auto& fish : run.world().agents) {
        if (fish.player()) continue;
        require(fish.wild_health && *fish.wild_health == wild_health_capacity(fish.species, fish.body_size),
                "Wild fish spawn at full health bar");
        ++wild;
    }
    require(wild > 0 && wild_health_capacity(Species::leviathan, 200) == Simulation::leviathan_health,
            "Leviathan keeps its fixed pool");
}

void cooperative_combat() {
    auto prey = fish(9, {318, 200}, Species::lanternfish, 15);
    prey.wild_health = 0.55F;
    const auto a = fish(1, {300, 197});
    const auto b = fish(2, {300, 203});
    Simulation solo(fixture({a, prey})), school(fixture({b, prey, a}));
    solo.step({Vec2{332, 200}});
    require(solo.find_agent(9) && solo.last_bites().size() == 1, "One bite does not kill yellow prey");
    school.step({Vec2{332, 200}});
    const auto& bites = school.last_bites();
    require(bites.size() == 2 && bites[0].attacker == 1 && !bites[0].lethal &&
        bites[1].attacker == 2 && bites[1].lethal, "Same-tick bites add in ID order");
    require(!school.find_agent(9) && school.last_meals().size() == 1 &&
        school.progress().reached(Milestone::first_swarm), "One reward for a successful swarm");
}

void swallow_contention() {
    auto world = fixture({fish(4, {300, 203}), fish(1, {300, 197}), fish(7, {318, 200}, Species::shoal)});
    Simulation run(world);
    run.step({Vec2{332, 200}});
    require(run.last_bites().size() == 1 && run.last_meals().size() == 1 && run.last_deaths().size() == 1 &&
            run.last_meals()[0].eater == 1 && run.last_meals()[0].prey == 7, "Only one swallow claim is awarded");
}

void wild_food_chain() {
    for (auto [size, remains, hit] : {std::array{16, 0, 1}, std::array{20, 1, 1}, std::array{32, 1, 0}}) {
        auto hunter = fish(2, {300, 200}, Species::shallow_hunter, 20);
        const auto victim = fish(3, {322, 200}, Species::lanternfish, static_cast<float>(size));
        Simulation run(fixture({fish(1, {750, 700}), hunter, victim}));
        run.step();
        require((run.find_agent(3) != nullptr) == (remains != 0), "Wild swallow uses same boundary");
        require(run.last_bites().size() == static_cast<std::size_t>(hit) && run.last_meals().empty(),
                "Wild bites use size rule and never supply the school");
        if (hit && remains) require(*run.find_agent(3)->wild_health < 0.85F * size, "Wild swarm deals damage");
    }
}

void lethal_predation() {
    auto small_hunter = fish(2, {300, 200}, Species::shallow_hunter, 15);
    Simulation run(fixture({fish(1, {317, 200}), small_hunter}));
    run.step({Vec2{380, 200}});
    require(run.population() == 1 && run.find_agent(2)->attack.phase == AttackPhase::windup,
            "Close contact is harmless until the telegraph finishes");
    advance(run, predator_tuning(Zone::sunlight).windup_ticks, {Vec2{317, 200}});
    require(run.game_over() && !run.find_agent(1) && run.last_deaths().size() == 1 &&
        run.last_deaths()[0].agent == 1, "Even slightly larger hunter kills on contact");
    require(run.statistics().losses == 1 && run.statistics().peak_population == 1 &&
            run.statistics().kills == 0, "A player loss counts once and does not erase the peak");
    const auto death_tick = run.tick();
    run.step({Vec2{200, 200}, true});
    require(run.tick() == death_tick, "Extinction freezes the run");
}

void predator_lunge() {
    require(lunge_appetite(Species::shallow_hunter, 22, 14) == 1 &&
            lunge_appetite(Species::barracuda, 28, 14) == 3 &&
            lunge_appetite(Species::gulper, 35, 14) == 4 &&
            lunge_appetite(Species::leviathan, 110, 82) == 6, "Appetite changes at the documented size boundaries");
    auto hunter = fish(20, {350, 400}, Species::barracuda);
    hunter.attack = {AttackPhase::windup, 1, {1, 0}, 4};
    std::vector<Agent> agents{hunter};
    for (AgentId id = 1; id <= 6; ++id) agents.push_back(fish(id, {395, 400}));
    Simulation compact(fixture(agents), 73, {Backend::grid});
    compact.step({Vec2{395, 400}});
    const auto* predator = compact.find_agent(20);
    require(compact.last_deaths().size() == 4 && compact.population() == 2 &&
            predator->sated_ticks == Simulation::predator_rest, "A lunge hits multiple fish and stops at its quota");
    for (AgentId id = 1; id <= 4; ++id) {
        require(compact.last_deaths()[id - 1].agent == id, "Multi-hit claims follow stable IDs");
    }
    agents = {hunter, fish(1, {395, 485})};
    Simulation miss(fixture(agents), 73, {Backend::grid});
    advance(miss, Simulation::lunge_ticks, {Vec2{395, 485}});
    require(miss.find_agent(20)->position.y == 400 && miss.find_agent(20)->attack.ticks == 1,
            "A lunge travels straight for its full duration");
    miss.step({Vec2{395, 485}});
    require(miss.find_agent(20)->attack.phase == AttackPhase::recovery &&
            miss.find_agent(20)->attack.ticks == Simulation::lunge_recovery && miss.population() == 1,
            "A miss leaves the predator in recovery");
}

void pack_hunt() {
    auto leader = fish(8, {340, 480}, Species::barracuda);
    leader.pursuit = 1;
    auto world = fixture({fish(1, {465, 480}), fish(9, {345, 515}, Species::barracuda), leader,
                          fish(10, {355, 443}, Species::barracuda)});
    Simulation run(world, 73), parallel(world, 73, {Backend::parallel, 128, 2});
    run.step({Vec2{465, 480}});
    parallel.step({Vec2{465, 480}});
    require(run.same_state(parallel) && run.digest() == parallel.digest(), "Pack orders reproduce on worker threads");
    require(run.find_agent(8)->pack_leader == 8 && run.find_agent(8)->flank == 0 &&
            run.find_agent(9)->pack_leader == 8 && run.find_agent(9)->flank == 1 &&
            run.find_agent(10)->pack_leader == 8 && run.find_agent(10)->flank == 2 &&
            run.find_agent(9)->pursuit == 1 && run.find_agent(10)->pursuit == 1, "Stable leader and opposing flanks share prey");
}

void predator_targeting() {
    const auto hunter = fish(20, {355, 200}, Species::shallow_hunter);
    auto world = fixture({fish(1, {300, 200}), fish(2, {290, 218}), fish(3, {285, 184}),
        fish(4, {275, 205}), fish(5, {445, 200}), hunter});
    Simulation isolated(world);
    isolated.step({Vec2{420, 210}});
    require(isolated.find_agent(20)->pursuit == 5, "Hunter prefers distant isolated fish to the nearest group");
    world.agents.erase(world.agents.begin() + 4);
    Simulation grouped(world);
    grouped.step({Vec2{305, 200}});
    require(grouped.find_agent(20)->pursuit != 0 && grouped.find_agent(20)->motion == Motion::hunting_player,
            "Hunter still pursues a grouped school");
}

void wild_responses() {
    Simulation fleeing(fixture({fish(1, {300, 200}), fish(2, {365, 200}, Species::shoal)}));
    fleeing.step({Vec2{300, 200}});
    require(fleeing.find_agent(2)->motion == Motion::fleeing && fleeing.find_agent(2)->velocity.x > 0,
        "Swallowable fish visibly flee from a nearby school");

    Simulation sting(fixture({fish(1, {300, 200}), fish(2, {312, 200}, Species::jellyfish)}));
    sting.step();
    require(!sting.game_over() && sting.last_deaths().empty() && sting.find_agent(1)->paralysis_ticks == 180 &&
            sting.find_agent(2)->pursuit == 0 && sting.find_agent(2)->trait_ticks == Agent::sting_cooldown,
        "Larger jellyfish stings without pursuing or killing");
    const auto stalled_at = sting.find_agent(1)->position;
    advance(sting, 180, {Vec2{780, 200}, true});
    require(sting.find_agent(1)->position == stalled_at && sting.find_agent(1)->paralysis_ticks == 0,
        "Stung fish stays in place for three seconds");

    Simulation counter(fixture({fish(1, {300, 200}), fish(2, {351, 200}, Species::shallow_hunter, 19)}));
    counter.step({Vec2{100, 200}});
    require(counter.find_agent(1)->velocity.x > 0, "School countersteers toward a nearby yellow predator");
}

void species_signatures() {
    Simulation puffer(fixture({fish(1, {300, 200}), fish(2, {317, 200}, Species::puffer)}));
    puffer.step({Vec2{360, 200}});
    require(puffer.find_agent(2)->inflated() && puffer.find_agent(2)->size() > 26 &&
            food_relation(14, puffer.find_agent(2)->size()) == FoodRelation::danger, "Biting inflates a puffer");
    auto inflated = *puffer.find_agent(2);
    Simulation timer(fixture({fish(1, {800, 700}), inflated}));
    advance(timer, Agent::inflation_duration - 1);
    require(timer.find_agent(2)->inflated(), "Inflation lasts until the last tick");
    timer.step();
    require(!timer.find_agent(2)->inflated() && timer.find_agent(2)->trait_ticks == Agent::inflation_cooldown,
            "Deflation starts a six-second cooldown");

    Simulation squid(fixture({fish(1, {310, 200}), fish(2, {380, 200}, Species::squid, 10)}));
    squid.step();
    require(squid.world().ink.size() == 1 && squid.world().ink.front().ticks == InkCloud::duration &&
            squid.find_agent(2)->motion == Motion::fleeing && squid.find_agent(2)->velocity.x > 25,
            "A threatened squid drops ink and accelerates away");
    auto covered = fixture({fish(1, {450, 400}), fish(2, {325, 400}, Species::shallow_hunter)});
    covered.agents.back().pursuit = 1;
    covered.ink.push_back({{450, 400}, 1});
    Simulation opacity(covered);
    opacity.step();
    require(opacity.find_agent(2)->pursuit == 0 && opacity.world().ink.empty(), "Ink breaks pursuit before dissipating");
    opacity.step();
    require(opacity.find_agent(2)->pursuit == 1, "Vision returns when the cloud expires");

    auto angler = fish(2, {430, 650}, Species::angler);
    const Vec2 light = angler_lure(angler);
    Simulation trap(fixture({fish(1, {light.x + 33, light.y}), angler}));
    trap.step({Vec2{light.x + 20, light.y + 30}});
    require(trap.find_agent(2)->attack.phase == AttackPhase::windup &&
            trap.find_agent(1)->velocity.x < 0 && trap.find_agent(1)->velocity.y == 0,
            "Angler's lure attracts nearby foragers and triggers an ambush");

    auto octopus = fish(2, {500, 730}, Species::octopus);
    auto vents = fixture({fish(1, {200, 650}), octopus});
    vents.hotspots.push_back({{500, 730}, 95, Zone::midnight});
    Simulation hiding(vents);
    hiding.step();
    require(hiding.find_agent(2)->camouflaged, "Octopus hides near a vent");
    vents.agents[0].position = {580, 730};
    vents.agents[1] = *hiding.find_agent(2);
    Simulation reveal(vents);
    reveal.step();
    require(!reveal.find_agent(2)->camouflaged && reveal.find_agent(2)->attack.phase == AttackPhase::windup &&
            reveal.find_agent(2)->trait_ticks == Agent::camouflage_cooldown, "A fish near the vents exposes the octopus");
}

void predator_digestion() {
    for (Species prey_species : {Species::player, Species::shoal}) {
        auto hunter = fish(9, {300, 200}, Species::shallow_hunter);
        if (prey_species == Species::player) hunter.attack = {AttackPhase::windup, 1, {1, 0}, 1};
        Simulation run(fixture({fish(1, {326, 198}, prey_species), fish(2, {327, 211}, prey_species),
                                fish(3, {740, 700}), hunter}));
        run.step({Vec2{326, 198}});
        const auto* sated = run.find_agent(9);
        require(run.last_deaths().size() == 1 && sated->sated_ticks == Simulation::predator_rest &&
                sated->pursuit == 0, "Eating either kind of prey starts the same digestion interval");
        const auto meal_position = sated->meal_position;
        const auto initial_distance = length_squared(sated->position - meal_position);
        for (unsigned tick = 1; tick <= Simulation::predator_rest; ++tick) {
            advance(run, 1, {Vec2{326, 198}});
            const auto* predator = run.find_agent(9);
            require(predator && predator->pursuit == 0 && predator->sated_ticks == Simulation::predator_rest - tick,
                "Digesting predator stays out of the hunt for the full interval");
            require(std::ranges::none_of(run.last_bites(), [](const auto& bite) { return bite.attacker == 9; }),
                "Digesting predator cannot bite");
        }
        require(length_squared(run.find_agent(9)->position - meal_position) > initial_distance + 150 * 150,
            "Predator swims away from its meal");
    }
}

void opening_nursery() {
    Simulation formal(73);
    const auto center = *formal.world().nursery;
    const auto near_start = [&](const Agent& agent) {
        return species_parameters(agent.species).diet != Diet::peaceful &&
            length_squared(agent.position - center) < Simulation::nursery_radius * Simulation::nursery_radius;
    };
    require(std::ranges::none_of(formal.world().agents, near_start), "No starting predators in the nursery");

    auto world = fixture({fish(1, {768, 419}), fish(9, {811, 419}, Species::shallow_hunter)});
    world.size = {2400, 2000};
    world.nursery = Vec2{188, 419};
    world.replenish_npcs = true;
    Simulation run(world, 73, {Backend::grid});
    advance(run, 1, {Vec2{768, 419}});
    require(run.find_agent(9)->velocity.x > 0 && run.find_agent(9)->pursuit == 0 && run.population() == 1,
        "An approaching predator turns away instead of hunting at the nursery boundary");
    advance(run, Simulation::replenishment_interval - 1, {Vec2{768, 419}});
    for (const auto& agent : run.world().agents) {
        if (agent.id <= 9 || species_parameters(agent.species).diet == Diet::peaceful) continue;
        require(length_squared(agent.position - *world.nursery) >=
            Simulation::nursery_radius * Simulation::nursery_radius, "No replenished hunter in the nursery");
    }

    auto charging = fish(2, {283, 410}, Species::barracuda);
    charging.attack = {AttackPhase::windup, 1, {1, 0}, 4};
    World inner = fixture({fish(1, {328, 410}), charging});
    inner.nursery = Vec2{100, 410};
    Simulation refuge(inner);
    advance(refuge, Simulation::lunge_ticks, {Vec2{328, 410}});
    require(refuge.population() == 1 && refuge.last_deaths().empty(), "A blind lunge cannot kill inside the nursery refuge");
}

void sprint_stamina() {
    Simulation normal(fixture()), sprint(fixture());
    const PlayerInput swim{Vec2{810, 200}};
    auto fast = swim;
    fast.sprint = true;
    normal.step(swim);
    sprint.step(fast);
    require(normal.breeding() == sprint.breeding(), "Sprint does not spend breeding progress");
    require(sprint.sprinting() && sprint.stamina() == 298, "Sprint spends stamina immediately");
    advance(normal, 19, swim);
    advance(sprint, 19, fast);
    require(sprint.school_center().x > normal.school_center().x + 10, "Sprint increases speed");
    advance(sprint, 130, fast);
    require(sprint.sprinting() && sprint.stamina() == 0, "Full sprint lasts 150 ticks");
    advance(sprint, 32, fast);
    require(!sprint.sprinting() && sprint.stamina() == 32, "Exhausted sprint recharges while held");
    sprint.step(swim);
    sprint.step(fast);
    require(!sprint.sprinting() && sprint.stamina() == 34, "A new press below threshold still recharges");
    advance(sprint, 266, fast);
    require(!sprint.sprinting() && sprint.stamina() == 300, "A held press cannot restart at any charge");
    sprint.step(swim);
    require(!sprint.sprinting() && sprint.stamina() == 300, "Release only rearms sprint");
    sprint.step(fast);
    require(sprint.sprinting(), "Can restart at sufficient stamina");
}

void sprint_bite() {
    for (const auto victim : {fish(2, {317, 200}, Species::puffer), fish(2, {317, 200}, Species::shoal)}) {
        const auto world = fixture({fish(1, {300, 200}), victim});
        Simulation swim(world), sprint(world);
        constexpr Vec2 target{360, 200};
        swim.step({target, false});
        sprint.step({target, true});
        const auto& normal = swim.last_bites();
        const auto& boosted = sprint.last_bites();
        require(normal.size() == 1 && boosted.size() == 1 && normal.front().attacker == 1 &&
                boosted.front().victim == 2, "Both modes bite on direct contact");
        if (victim.species == Species::puffer) {
            require(sprint.stamina() == 298, "Even a boosted non-lethal bite still spends sprint stamina");
            require(!normal.front().lethal && !boosted.front().lethal, "Both swarm bites leave this prey alive");
            near(boosted.front().damage, 3 * normal.front().damage, "Sprint triples a swarm bite");
            near(*sprint.find_agent(2)->wild_health, 0.85 * victim.body_size - boosted.front().damage,
                 "The boosted bite is applied to prey health");
        } else {
            require(sprint.stamina() == 300, "A whole-fish meal refills the stamina spent on the sprint");
            require(normal.front().lethal && boosted.front().lethal, "Edible prey is swallowed in either mode");
            near(boosted.front().damage, normal.front().damage, "Sprint does not change a swallow");
        }
    }
}

void spread_transition() {
    const auto world = fixture({fish(1, {280, 200}), fish(2, {300, 210}), fish(3, {320, 195}),
                                fish(4, {300, 180})});
    Simulation compact(world, 1), spread(world, 1), indexed(world, 1, {Backend::grid});
    const PlayerInput wide{Vec2{300, 200}, false, true};
    for (unsigned tick = 1; tick <= Simulation::spread_transition; ++tick) {
        spread.step(wide);
        indexed.step(wide);
        require(spread.same_state(indexed) && spread.digest() == indexed.digest(), "Spread is backend independent");
        require(spread.spread() == static_cast<float>(tick) / Simulation::spread_transition, "Spread ramps each tick");
    }
    near(spread.forage_radius() / compact.forage_radius(), 1.6, "Spread extends automatic foraging");
    advance(spread, 150, wide);
    advance(compact, 174, {wide.target});
    const auto dispersion = [](const Simulation& run) {
        double sum = 0;
        for (const auto& agent : run.world().agents) {
            sum += length_squared(agent.position - run.school_center());
        }
        return sum;
    };
    require(dispersion(spread) > 1.5 * dispersion(compact), "Spread separates fish in world space");
    advance(spread, 23, {wide.target});
    require(spread.spread() > 0, "Release does not immediately compact the formation");
    spread.step({wide.target});
    require(spread.spread() == 0, "Release finishes after 24 ticks");
}

void unfed_school_survives() {
    for (const float breeding : {0.0F, 22.0F}) {
        auto world = fixture({fish(5, {315, 790}), fish(1, {300, 780}), fish(8, {310, 810})});
        world.breeding = breeding;
        Simulation run(world);
        for (unsigned tick = 0; tick < 3600; ++tick) {
            run.step({Vec2{300, 800}, tick % 120 < 40});
            require(run.breeding() == breeding && run.population() == 3 &&
                    run.last_deaths().empty() && !run.last_birth(), "Unfed school is safe without predators");
        }
        require(run.tick() == 3600 && zone_at(run.world().depth_at(run.school_center())) == Zone::midnight,
                "Midnight does not drain progress or population");
    }
}

void automatic_birth() {
    auto world = fixture();
    world.breeding = Simulation::breeding_goal - zone_parameters(Zone::sunlight).food_breeding;
    world.food = {{{300, 200}, 1}};
    Simulation run(world);
    run.step();
    require(run.population() == 1 && !run.last_birth() && run.breeding() == world.breeding,
            "No birth while there is free capacity in the bar");
    world.food = {{{300, 200}}};
    Simulation feeding(world);
    feeding.step();
    require(feeding.breeding() == 0 && feeding.last_birth() == 2 && feeding.population() == 2 &&
        feeding.find_agent(2)->position == feeding.find_agent(1)->position &&
        feeding.progress().reached(Milestone::first_birth), "Exact fill produces one birth at the school center");
    feeding.step();
    require(!feeding.last_birth(), "Birth event is only published on its own tick");
    require(feeding.statistics().peak_population == 2 && feeding.statistics().kills == 0,
            "Birth increases peak population; plankton does not count as a kill");
    invariants(feeding);
}

void birth_cap() {
    auto world = fixture({});
    constexpr std::size_t level_one_cap = 30;
    for (AgentId id = 1; id <= level_one_cap; ++id) world.agents.push_back(fish(id, {300, 200}));
    world.food.resize(12, {{300, 200}});
    Simulation full(world);
    full.step();
    require(full.level() == 1 && full.school_capacity() == 30, "Level one holds thirty fish");
    require(full.population() == level_one_cap && !full.last_birth() &&
            full.breeding() == Simulation::breeding_goal, "A capped school retains a full bar without overflow");
    advance(full, 240);
    require(full.population() == level_one_cap && full.breeding() == Simulation::breeding_goal &&
            !full.find_agent(31), "Capped progress persists without producing another fish");
    invariants(full);

    world.food.clear();
    world.breeding = full.breeding();
    world.agents[0].position = {317, 200};
    for (std::size_t i = 1; i < world.agents.size(); ++i) world.agents[i].position = {700, 600};
    world.agents.push_back(fish(31, {300, 200}, Species::shallow_hunter, 15));
    world.agents.back().attack = {AttackPhase::windup, 1, {1, 0}, 1};
    Simulation replacement(world);
    replacement.step({Vec2{380, 200}});
    require(!replacement.find_agent(1) && replacement.last_birth() == 32 &&
            replacement.population() == level_one_cap && replacement.breeding() == 0,
            "Stored progress replaces a lost fish after predation and clears");
    invariants(replacement);
}

World feast(std::size_t slots) {
    auto world = fixture({fish(1, {300, 200}), fish(2, {301, 201})});
    world.food.resize(slots, {{300, 200}});
    return world;
}

void growth_and_size() {
    Simulation run(feast(90), 73);
    run.step();
    require(run.level() == 2 && run.growth() > 0 && run.body_size() > 14 && run.population() == 3,
        "Threshold raises the level, keeps overflow and includes a same-tick newborn");
    require(run.newly_edible(Species::puffer) && !run.newly_edible(Species::shoal) &&
            run.relation_to(Species::leviathan) == FoodRelation::danger &&
            run.relation_to(Species::shallow_hunter) == FoodRelation::swarm,
            "Level two unlocks puffer and still distinguishes swarm prey and danger");
    invariants(run);
    require(run.last_birth() == 3 && run.breeding() == 0, "Overflow fills at most one birth per step");
    require(run.statistics().upgrades == std::vector<Upgrade>{Upgrade::swift_fins} && run.effects().speed == 1.12F &&
            run.progress().reached(Milestone::first_evolution), "Level two applies Swift Fins at once");
    const auto before = run.digest();
    run.step({Vec2{680, 200}, true});
    require(run.tick() == 2 && run.digest() != before, "A level-up does not pause the simulation");
}

void growth_diminishes() {
    Simulation normal(fixture({fish(1, {300, 200}), fish(2, {318, 200}, Species::shoal, 10)}));
    Simulation tiny(fixture({fish(1, {300, 200}), fish(2, {315, 200}, Species::shoal, 2)}));
    normal.step({Vec2{322, 200}});
    tiny.step({Vec2{322, 200}});
    require(normal.last_meals().size() == 1 && tiny.last_meals().size() == 1, "Both sizes are edible");
    require(normal.breeding() == normal.last_meals().front().breeding &&
            tiny.breeding() > 0 && tiny.breeding() < normal.breeding(), "Eating fish fills the bar");
    require(tiny.growth() * 20 < normal.growth(), "Tiny prey grants disproportionately less growth");
}

void feeding_combo() {
    Simulation run(feast(7)), repeat(feast(7));
    run.step();
    repeat.step();
    require(run.last_meals().size() == 7 && run.feeding_combo() == 7, "Each meal advances a shared streak");
    const auto& meals = run.last_meals();
    for (std::size_t i = 0; i < meals.size(); ++i) {
        near(meals[i].growth, meals.front().growth * (1 + .10 * std::min<std::size_t>(i, 5)),
             "Growth rises per meal and caps at a 50% bonus");
    }
    near(run.growth_multiplier(), 1.5, "Combo multiplier caps at 1.5");
    require(run.same_state(repeat) && run.digest() == repeat.digest(), "Same-tick combo order is reproducible");
    advance(run, Simulation::combo_window - 1);
    require(run.feeding_combo() == 7, "The streak persists just before its deadline");
    run.step();
    require(run.feeding_combo() == 0 && run.growth_multiplier() == 1, "The streak expires after two seconds");
}

void school_capacity_scaling() {
    static_assert(Simulation::player_limit == 90 && Simulation::school_capacity_per_level == 10);
    // The capacity rises 30, 40, ..., 90 as levels are gained; a level-up never removes fish.
    Simulation run(feast(3000), 73);
    std::array<bool, Simulation::max_level + 1> seen{};
    std::size_t previous_capacity = 0;
    const auto check = [&] {
        const auto level = run.level();
        require(run.school_capacity() == 30 + 10 * (level - 1), "Capacity is 30 + 10 per level above the first");
        require(run.school_capacity() >= previous_capacity && run.population() <= run.school_capacity(),
                "Capacity never shrinks and the school never exceeds it");
        previous_capacity = run.school_capacity();
        seen[level] = true;
    };
    for (unsigned tick = 0; tick < 1200; ++tick) {
        check();
        run.step();
        check();
    }
    require(run.level() == Simulation::max_level && run.school_capacity() == Simulation::player_limit,
            "Level seven reaches the absolute maximum of ninety");
    for (unsigned level = 1; level <= Simulation::max_level; ++level) require(seen[level], "Every level observed");
    invariants(run);
}

void large_school_moves() {
    // Regression: the formation spiral fed sin_cos angles beyond its [-128, 128] range from rank 54
    // on, turning every formation offset into NaN and freezing schools larger than 53 fish.
    std::vector<Agent> school;
    for (AgentId id = 1; id <= Simulation::player_limit; ++id) {
        school.push_back(fish(id, {2000.0F + static_cast<float>(id % 10) * 30.0F, 2000.0F + static_cast<float>(id / 10) * 30.0F}));
    }
    World world{{6000, 6000}, std::move(school)};
    Simulation run(world);
    const auto start = run.school_center();
    advance(run, 120, {Vec2{4500, 2000}});
    for (const auto& fish : run.world().agents) {
        require(is_finite(fish.position) && is_finite(fish.velocity), "A full school keeps finite motion");
    }
    require(run.school_center().x > start.x + 300, "A full school still follows its target");
}

void school_capacity_growth_beyond_thirty() {
    // At level 1 a thirty-strong school is full; after the level-up the same school breeds again.
    auto world = fixture({});
    for (AgentId id = 1; id <= 30; ++id) world.agents.push_back(fish(id, {300, 200}));
    world.food.resize(90, {{300, 200}});
    Simulation run(world, 73);
    run.step();
    require(run.level() == 2 && run.school_capacity() == 40, "The meal levels the school up");
    require(run.population() == 30 && run.breeding() == Simulation::breeding_goal,
            "The level-up tick resolves after births, so the full bar waits one tick");
    run.step();
    require(run.population() == 31 && run.last_birth() == 31 && run.breeding() == 0,
            "The raised capacity lets the stored bar breed on the next tick");
    advance(run, 240);
    require(run.population() <= 40, "Births stop at the level-two capacity");
    invariants(run);
}

void school_spacing() {
    for (const auto count : {3u, 10u, 30u}) {
        for (const auto grown : {false, true}) {
            World world{{3000, 2000}, {}};
            for (AgentId i = 0; i < count; ++i) {
                world.agents.push_back(fish(i + 1, {1000.0F + static_cast<float>(i % 7),
                                                    500.0F + static_cast<float>(i / 7)}));
            }
            if (grown) world.food.resize(3000, {{1000, 500}});
            Simulation run(world, 73, {Backend::grid});
            run.step({Vec2{1000, 500}});
            constexpr Vec2 cursor{1100, 600};
            advance(run, 120, {cursor});
            require(run.level() == (grown ? Simulation::max_level : 1), "Check small and grown schools");
            const auto center = run.school_center();
            require(length_squared(center - cursor) < 30 * 30, "School remains centered on the cursor");
            const float separation = run.body_size() * (grown ? 0.68F : 1.4F);
            const float radius = grown ? 260.0F : 105.0F;
            for (const auto& agent : run.world().agents) {
                require(length_squared(agent.position - center) < radius * radius, "School remains compact");
                for (const auto& other : run.world().agents) {
                    if (agent.id >= other.id) continue;
                    require(length_squared(agent.position - other.position) > separation * separation,
                            "Small and large groups leave visible space between fish centers");
                }
            }
        }
    }
}

void wild_wall_turns() {
    auto world = fixture({fish(1, {450, 450})});
    const std::array starting_points{Vec2{0, 0}, Vec2{900, 1}, Vec2{899, 900}, Vec2{1, 899}};
    for (std::size_t i = 0; i < starting_points.size(); ++i) {
        auto wild = fish(static_cast<AgentId>(i + 2), starting_points[i], Species::puffer);
        wild.velocity = normalized(wild.position - Vec2{450, 450}) * 60.0F;
        world.agents.push_back(wild);
    }
    Simulation run(world, 73, {Backend::grid});
    std::array<unsigned, 4> residence{};
    for (unsigned tick = 0; tick < 3600; ++tick) {
        run.step();
        for (std::size_t i = 0; i < residence.size(); ++i) {
            const auto position = run.world().agents[i + 1].position;
            const float gap = std::min({position.x, position.y, 900 - position.x, 900 - position.y});
            residence[i] = gap <= 15 ? residence[i] + 1 : 0;
            require(residence[i] <= 100, "Wild fish must turn away rather than remain at a wall");
        }
    }
}

void trait_effects() {
    constexpr std::array order{Upgrade::swift_fins, Upgrade::fertile, Upgrade::glow_eyes,
                               Upgrade::tight_school, Upgrade::burst, Upgrade::tight_school};
    require(!trait_for_level(0) && !trait_for_level(1) && !trait_for_level(Simulation::max_level + 1),
            "Only levels two to seven grant a trait");
    for (unsigned level = 2; level <= Simulation::max_level; ++level) {
        require(trait_for_level(level) == order[level - 2], "Fixed trait order");
    }
    for (unsigned seed = 0; seed < 4; ++seed) {
        Simulation run(feast(3000), seed);
        EvolutionEffects expected;
        std::vector<Upgrade> gained;
        require(run.effects() == expected && run.body_size() == school_body_size(1), "Level one has no trait");
        for (unsigned tick = 1; tick <= 60; ++tick) {
            const auto level = run.level();
            run.step();
            require(run.tick() == tick, "Every step advances while the school levels up");
            if (run.level() == level) continue;
            require(run.level() == level + 1, "At most one level per tick");
            const auto trait = order[run.level() - 2];
            switch (trait) {
                case Upgrade::swift_fins: expected.speed *= 1.12F; break;
                case Upgrade::fertile: expected.breeding_gain *= 1.25F; break;
                case Upgrade::glow_eyes: expected.perception *= 1.20F; break;
                case Upgrade::tight_school: expected.counter_damage *= 1.30F; break;
                case Upgrade::burst:
                    expected.frenzy_bonus += 90;
                    expected.feed_gain *= 1.25F;
                    break;
            }
            gained.push_back(trait);
            require(run.effects() == expected, "Trait applies cumulatively");
            require(run.statistics().upgrades == gained, "Statistics preserve trait order and repeats");
            require(run.body_size() == school_body_size(run.level()), "School size follows the level table");
        }
        invariants(run);
        require(run.level() == Simulation::max_level && run.growth_needed() == 0, "Seven-level cap");
        require(gained == std::vector<Upgrade>(order.begin(), order.end()) && run.effects().counter_damage > 1.68F,
                "All six level traits, with Tight School stacked twice");
    }
}

void ocean_zones() {
    require(zone_at(0) == Zone::sunlight && zone_at(std::nextafter(0.25F, 0.0F)) == Zone::sunlight &&
        zone_at(0.25F) == Zone::twilight && zone_at(std::nextafter(0.60F, 0.0F)) == Zone::twilight &&
        zone_at(0.60F) == Zone::midnight && zone_at(1) == Zone::midnight, "Depth boundaries");
    Simulation run(73);
    require(run.world().size == Vec2{20000, 16000}, "Formal ocean dimensions");
    std::array<unsigned, static_cast<std::size_t>(Species::count)> counts{};
    for (const auto& agent : run.world().agents) {
        const auto& parameters = species_parameters(agent.species);
        ++counts[static_cast<std::size_t>(agent.species)];
        require(agent.body_size == parameters.size && zone_at(run.world().depth_at(agent.position)) ==
            parameters.habitat, "Initial species size and habitat");
    }
    // The basin keeps the rectangle's density: each band's counts scale with its open water.
    std::size_t expected_wild = 0;
    for (std::size_t i = 1; i < counts.size(); ++i) {
        const auto& parameters = species_parameters(static_cast<Species>(i));
        const auto& band = zone_parameters(parameters.habitat);
        auto permille = static_cast<std::size_t>(
            basin_open_fraction(run.world(), band.top, band.bottom) * 1000.0F + .5F);
        if (permille >= 950) permille = 1000;  // nearly open bands keep the rectangle's counts
        const auto expected = std::max<std::size_t>(1, parameters.maximum * permille / 1000);
        require(counts[i] == expected, "All twelve wild species present at their band density");
        expected_wild += expected;
    }
    const auto wild = run.world().agents.size() - run.population();
    require(wild == expected_wild && wild >= 4000 && wild <= 6200 &&
            counts[static_cast<std::size_t>(Species::leviathan)] == 1, "Formal population and unique boss");
}

void wildlife_replenishment() {
    World world{{7200, 6000}, {fish(1, {2400, 1000})}, {}, true};
    Simulation run(world, 73, {Backend::grid});
    advance(run, Simulation::replenishment_interval - 1);
    require(run.world().agents.size() == 1, "Replenishment is periodic");
    run.step();
    std::array<std::size_t, static_cast<std::size_t>(Species::count)> counts{};
    for (const auto& agent : run.world().agents) {
        if (agent.player()) continue;
        ++counts[static_cast<std::size_t>(agent.species)];
        require(agent.species != Species::leviathan &&
            length_squared(agent.position - run.school_center()) >= 275.0 * 275.0 &&
            zone_at(run.world().depth_at(agent.position)) == species_parameters(agent.species).habitat,
            "Replenishment respects clearance and habitat and never spawns the boss");
    }
    for (std::size_t i = 1; i < static_cast<std::size_t>(Species::leviathan); ++i) {
        require(counts[i] > 0 && counts[i] <= species_parameters(static_cast<Species>(i)).maximum,
            "Every eligible depleted species replenishes within its cap");
    }
}

void ocean_basin() {
    // Test arenas keep the plain rectangle.
    const Simulation arena(fixture());
    const auto flat = basin_span(arena.world(), 450);
    require(!arena.world().basin && flat.left == 0 && flat.right == 900 && basin_floor(arena.world(), 450) == 900,
            "Worlds without a basin keep the rectangle");

    const Simulation run(73);
    const auto& world = run.world();
    require(world.basin, "The normal ocean is a basin");
    const auto top = basin_span(world, 0);
    require(top.left == 0 && top.right == world.size.x, "The sunlit surface spans the whole width");
    for (int i = 0; i <= 100; ++i) {
        const auto span = basin_span(world, world.size.y * i / 100.0F);
        require(span.right - span.left > world.size.x * .18F, "Open water never pinches shut");
    }
    const auto abyss = basin_span(world, world.size.y * .95F);
    const auto lair_floor = basin_span(world, world.size.y * .98F);
    require(lair_floor.right - lair_floor.left < world.size.x * .30F, "The walls funnel into a narrow abyss");
    const auto& boss = *std::ranges::find(world.agents, Species::leviathan, &Agent::species);
    require(inside_basin(world, boss.position) && boss.position.x > abyss.left && boss.position.x < abyss.right,
            "The Leviathan's lair lies inside the abyss");
    for (const auto& fish : world.agents) require(inside_basin(world, fish.position), "Every fish starts in open water");
    for (const auto& food : world.food) require(inside_basin(world, food.position), "Plankton starts in open water");
    for (const auto& spot : world.hotspots) {
        require(inside_basin(world, spot.center, spot.radius), "Every resource site lies wholly in open water");
    }
    const Vec2 rock{1000, world.size.y * .85F};
    require(!inside_basin(world, rock), "Points behind the wall are rock");
    require(inside_basin(world, confine_to_basin(world, rock)), "Confinement returns to open water");

    // Fish pressed against the rock wall and floor stay in open water and keep moving.
    World shaped{world.size, {fish(1, {basin_span(world, 13000).left + 30, 13000}),
                              fish(2, {basin_span(world, 13000).left + 60, 13030}),
                              fish(3, {10000, basin_floor(world, 10000) - 40}, Species::barracuda)}};
    shaped.basin = true;
    Simulation pressed(shaped);
    for (int i = 0; i < 300; ++i) {
        pressed.step({Vec2{0, world.size.y}});
        for (const auto& fish : pressed.world().agents) {
            require(inside_basin(pressed.world(), fish.position), "Walls and floor contain every fish");
        }
    }
}

void school_follows_canyon() {
    // A target straight below the school, across the rock of a canyon bend: the school follows the
    // open water down instead of pressing against the wall.
    World shaped{{20000, 16000}, {}};
    shaped.basin = true;
    const float start_y = 16000 * .80F;
    const auto span = basin_span(shaped, start_y);
    const float x = (span.left + span.right) * .5F;
    for (AgentId id = 1; id <= 5; ++id) shaped.agents.push_back(fish(id, {x + static_cast<float>(id) * 12, start_y}));
    Simulation run(shaped);
    const Vec2 below{x, 16000 * .95F};
    bool crosses_rock = false;
    for (int i = 1; i < 32; ++i) crosses_rock = crosses_rock || !inside_basin(shaped, run.school_center() + (below - run.school_center()) * (i / 32.0F));
    require(crosses_rock, "The straight path to the target crosses the canyon wall");
    advance(run, 1800, {below});
    for (const auto& fish : run.world().agents) require(inside_basin(run.world(), fish.position), "The school stays in open water");
    require(run.school_center().y > start_y + 1500, "The school descends the canyon toward a target behind the rock");
}

void school_rests_on_wall() {
    // The cursor far inside the side rock: the school gathers along the wall and settles in open
    // water instead of pinning fish flat against the rock.
    World shaped{{20000, 16000}, {}};
    shaped.basin = true;
    const float y = 16000 * .45F;
    const auto span = basin_span(shaped, y);
    for (AgentId id = 1; id <= 30; ++id) {
        shaped.agents.push_back(fish(id, {span.left + 400 + static_cast<float>(id % 6) * 25, y + static_cast<float>(id / 6) * 25}));
    }
    Simulation run(shaped);
    const PlayerInput into_rock{Vec2{span.left - 3000, y}};
    advance(run, 600, into_rock);
    unsigned pinned = 0, samples = 0;
    for (int tick = 0; tick < 120; ++tick) {
        run.step(into_rock);
        for (const auto& fish : run.world().agents) {
            const auto edge = basin_span(run.world(), fish.position.y);
            pinned += fish.position.x - edge.left < 2.0F;
            ++samples;
        }
    }
    // Before formation spots were kept in open water about a third of the school sat pinned on the wall line.
    require(pinned * 20 < samples, "A school led into the rock settles off the wall instead of pinning against it");
}

void hotspot_layout() {
    const Simulation first(73), repeat(73), different(74);
    const auto& world = first.world();
    require(world.hotspots == repeat.world().hotspots && world.hotspots != different.world().hotspots &&
            first.same_state(repeat) && first.digest() == repeat.digest(), "The ocean layout is seeded");
    const auto inside = [](Vec2 point, const Hotspot& spot) {
        return length_squared(point - spot.center) <= spot.radius * spot.radius;
    };
    for (const auto zone : {Zone::sunlight, Zone::twilight, Zone::midnight}) {
        const auto sites = std::ranges::count(world.hotspots, zone, &Hotspot::zone);
        require(sites == 4, "Four seeded landmarks for each depth band");
        unsigned total = 0, clustered = 0, anchored_prey = 0, anchored_predators = 0;
        for (const auto& food : world.food) {
            if (zone_at(world.depth_at(food.position)) != zone) continue;
            ++total;
            if (std::ranges::any_of(world.hotspots, [&](const Hotspot& spot) { return inside(food.position, spot); })) {
                ++clustered;
            }
            if (food.hotspot) {
                const auto& site = world.hotspots.at(*food.hotspot);
                require(site.zone == zone && inside(food.position, site), "Plankton begins inside its assigned site");
            }
        }
        require(clustered * 10 >= total * 4 && clustered * 10 <= total * 6,
                "Actual plankton density is concentrated without emptying the open ocean");
        for (const auto& fish : world.agents) {
            if (!fish.hotspot) continue;
            const auto& site = world.hotspots.at(*fish.hotspot);
            if (site.zone != zone) continue;
            const auto& species = species_parameters(fish.species);
            require(species.habitat == site.zone && inside(fish.position, site), "Wildlife begins inside its anchor");
            if (species.diet == Diet::peaceful) ++anchored_prey;
            else ++anchored_predators;
        }
        require(anchored_predators >= static_cast<unsigned>(sites), "Every tier has predators linked to hotspots");
        if (zone != Zone::midnight) require(anchored_prey >= 40, "Small prey cluster in the shallower tiers");
    }
}

void hotspot_patrol() {
    auto world = fixture({fish(1, {100, 770}), fish(2, {690, 170}, Species::shallow_hunter)});
    world.hotspots.push_back({{420, 113}, 90, Zone::sunlight});
    world.agents[1].hotspot = 0;
    world.food.push_back({{423, 108}, 1, 0});
    Simulation run(world, 73, {Backend::grid});
    Simulation parallel(world, 73, {Backend::parallel, 128, 2});
    const auto distance = [&] { return length_squared(run.find_agent(2)->position - world.hotspots[0].center); };
    const auto initial = distance();
    for (unsigned i = 0; i < 180; ++i) {
        run.step();
        parallel.step();
        require(run.same_state(parallel) && run.digest() == parallel.digest(), "Worker patrol reproduces exact state");
    }
    require(distance() < initial && run.find_agent(2)->hotspot == 0 &&
            run.find_agent(2)->motion == Motion::cruise, "A non-pursuing predator returns to its patrol anchor");
    const auto& food = run.world().food.front();
    require(food.active() && food.hotspot == 0 &&
            length_squared(food.position - world.hotspots[0].center) <= 90 * 90,
            "A replenished slot retains its original hotspot");
}

void ecology_resources() {
    auto swimmer = fish(1, {410, 400});
    swimmer.velocity = {214, 0};
    auto hunter = fish(2, {315, 400}, Species::shallow_hunter);
    hunter.pursuit = 1;
    auto kelp = fixture({swimmer, hunter});
    kelp.hotspots.push_back({{410, 400}, 95, Zone::twilight});
    Simulation hidden(kelp, 73, {Backend::grid});
    hidden.step({Vec2{750, 400}});
    near(hidden.find_agent(1)->velocity.x, 214 * .85F, "Kelp slows the school");
    require(hidden.find_agent(2)->pursuit == 0, "A hunter loses the school as it enters kelp");
    hidden.step({Vec2{750, 400}});
    require(hidden.find_agent(2)->pursuit == 0, "Kelp limits perception on later ticks too");

    auto harvested = fixture({fish(1, {410, 400})});
    harvested.hotspots = kelp.hotspots;
    harvested.food.push_back({{410, 400}, 0, 0});
    Simulation stock(harvested, 73, {Backend::grid});
    stock.step();
    require(stock.world().hotspots.front().abundance == Hotspot::full_abundance - Hotspot::harvest_cost &&
            stock.world().food.front().cooldown_ticks > Food::respawn_ticks, "Harvest depletes richness and delays the next spawn");
    harvested.hotspots.front().abundance = 0;
    harvested.food.clear();
    Simulation regrowth(harvested);
    advance(regrowth, Hotspot::full_abundance - 1);
    require(regrowth.world().hotspots.front().richness() < 1, "An exhausted site has not fully recovered early");
    regrowth.step();
    require(regrowth.world().hotspots.front().richness() == 1, "An untouched site recovers in 75 seconds");

    auto leftovers = fixture({fish(1, {400, 400}), fish(2, {600, 600}, Species::shrimp)});
    leftovers.food = {{{400, 400}, 0, {}, true, 50, 3},
                      {{600, 600}, 0, {}, true, 50, 3}, {{100, 100}, 0, {}, true, 1, 3}};
    Simulation scraps(leftovers, 73, {Backend::parallel, 128, 2});
    scraps.step();
    require(scraps.world().food.size() == 2 && scraps.world().food[0].portions == 2 &&
            scraps.world().food[1].portions == 2 && scraps.breeding() == 5 && scraps.feeding_combo() == 1 &&
            scraps.last_meals().size() == 1, "Player and shrimp eat scraps, and expired scraps disappear");
    require(scraps.world().food.front().position.y > 400, "Scraps sink before expiring");
}

void leviathan_lunge() {
    const Vec2 start{442, 855};
    Simulation run(fixture({fish(1, start), fish(2, {400, 855}, Species::leviathan, 20)}));
    const float health = *run.find_agent(2)->wild_health;
    run.step({start});
    const auto windup = run.find_agent(2)->attack;
    require(windup.phase == AttackPhase::windup && windup.ticks == 60 && windup.prey_remaining == 6,
            "Leviathan must announce a one-second six-fish lunge");
    const Vec2 dodge{442, 770};
    advance(run, 59, {dodge, true});
    require(run.find_agent(2)->attack.ticks == 1 && run.find_agent(2)->attack.phase == AttackPhase::windup,
            "The warning must last the full second");
    run.step({dodge, true});
    require(run.find_agent(2)->attack.phase == AttackPhase::lunge && run.find_agent(2)->attack.heading == windup.heading,
            "The lunge follows the locked warning direction");
    advance(run, Simulation::lunge_ticks, {dodge, true});
    const auto recovery = *run.find_agent(2);
    require(run.population() == 1 && recovery.attack.phase == AttackPhase::recovery && recovery.attack.ticks == 72,
            "Dodge succeeds and a miss leaves a longer recovery");
    advance(run, 65, {recovery.position, true});
    require(run.find_agent(2) && *run.find_agent(2)->wild_health < health &&
            run.find_agent(2)->position == recovery.position, "The school can bite during the recovery");
}

void leviathan_crowding() {
    // A ring of school fish closes on a small test boss: only leviathan_bite_slots bites land per tick,
    // while an ordinary fish of the same size takes every bite. A bite also cuts the boss's rest short.
    const auto bites_on = [](Species species) {
        auto boss = fish(50, {320, 400}, species, 20);
        boss.wild_health = 1000;
        boss.sated_ticks = 600;
        std::vector<Agent> agents;
        for (AgentId id = 1; id <= 14; ++id) {
            const float angle = 6.2831853F * static_cast<float>(id) / 14.0F;
            agents.push_back(fish(id, {320 + 12 * std::cos(angle), 400 + 12 * std::sin(angle)}));
        }
        agents.push_back(boss);
        Simulation run(fixture(agents));
        run.step({Vec2{320, 400}});
        const auto count = std::ranges::count(run.last_bites(), AgentId{50}, &BiteEvent::victim);
        return std::pair{static_cast<unsigned>(count), run.find_agent(50)->sated_ticks};
    };
    const auto [boss_bites, boss_rest] = bites_on(Species::leviathan);
    const auto [plain_bites, plain_rest] = bites_on(Species::gulper);
    require(plain_bites > Simulation::leviathan_bite_slots, "The ring reaches more mouths than the boss allows");
    require(boss_bites == Simulation::leviathan_bite_slots, "Only leviathan_bite_slots bites land per tick");
    require(boss_rest <= Simulation::leviathan_bitten_rest && plain_rest > Simulation::leviathan_bitten_rest,
            "Biting the Leviathan cuts its rest short");
}

void victory_and_continuation() {
    auto boss = fish(7, {320, 858}, Species::leviathan, 19);
    boss.wild_health = 0.55F;
    auto world = fixture({fish(1, {300, 854}), fish(2, {301, 862}), fish(3, {266, 865}),
                           fish(4, {280, 839}), fish(5, {276, 861}), boss});
    world.replenish_npcs = true;
    Simulation run(world, 73, {Backend::grid});
    run.step({Vec2{338, 858}});
    require(run.won() && !run.game_over() && !run.find_agent(7), "Eating the Leviathan wins");
    require(run.statistics().kills == 1, "Multiple attackers receive exactly one kill for the Leviathan");
    const auto victory_position = run.school_center();
    advance(run, 250, {Vec2{325, 855}});
    require(run.tick() == 251 && run.won() && !run.game_over() &&
            run.school_center() != victory_position, "Winning allows movement and play to continue");
    require(std::ranges::none_of(run.world().agents, [](const auto& agent) {
        return agent.species == Species::leviathan;
    }), "No second boss");
}

void leviathan_return() {
    const auto bosses = [](const Simulation& run) {
        std::vector<const Agent*> found;
        for (const auto& agent : run.world().agents) {
            if (agent.species == Species::leviathan) found.push_back(&agent);
        }
        return found;
    };
    // Before victory nothing returns, however long the run.
    Simulation waiting(fixture({fish(1, {120, 120}), fish(9, {450, 859}, Species::leviathan, 20)}));
    advance(waiting, Simulation::leviathan_return_ticks + 60, {Vec2{120, 120}});
    require(bosses(waiting).size() <= 1, "No Leviathan rises before victory");

    // A wide, deep test ocean: the lairs sit at x = 4000 (the original) and 2000 / 6000.
    const Vec2 lair{4000, 4000 * species_parameters(Species::leviathan).preferred_depth};
    auto boss = fish(7, lair, Species::leviathan, 19);
    boss.wild_health = 0.55F;
    std::vector<Agent> agents{fish(1, lair + Vec2{-20, -6}), fish(2, lair + Vec2{-19, 4}),
                              fish(3, lair + Vec2{-40, 0}), fish(4, lair + Vec2{-30, -12}), boss};
    Simulation run(World{{8000, 4000}, agents}, 73, {Backend::grid});
    const PlayerInput stay{lair};
    run.step({lair + Vec2{40, 0}});
    require(run.won() && bosses(run).empty(), "Eating the Leviathan wins and leaves the abyss empty");

    advance(run, Simulation::leviathan_return_ticks - 1, stay);
    require(bosses(run).empty(), "The abyss stays empty for leviathan_return_ticks");
    run.step(stay);
    auto risen = bosses(run);
    require(risen.size() == 1, "One Leviathan rises after leviathan_return_ticks");
    const auto& first = *risen.front();
    require(first.body_size == species_parameters(Species::leviathan).size &&
            first.wild_health == Simulation::leviathan_health, "A returning Leviathan is full size and health");
    require(length_squared(first.position - run.leviathan_home(first.id)) < 1 &&
            std::abs(first.position.x - lair.x) > Simulation::leviathan_rise_clearance,
            "It rises at a side lair, not on the school parked over the original one");

    advance(run, Simulation::leviathan_return_ticks, stay);
    require(bosses(run).size() == 1, "Leviathans come back one at a time");
    run.step(stay);
    risen = bosses(run);
    require(risen.size() == 2 && run.leviathan_home(risen[0]->id).x != run.leviathan_home(risen[1]->id).x,
            "A second Leviathan rises at the other side lair");
    advance(run, Simulation::leviathan_return_ticks * 2, stay);
    require(bosses(run).size() == 2, "The lair under the school stays empty");

    // Leave the original lair: its Leviathan rises once the school is clear of it.
    const PlayerInput leave{Vec2{lair.x, 900}};
    unsigned waited = 0;
    while (bosses(run).size() == 2 && waited < 60 * 60) {
        run.step(leave);
        ++waited;
    }
    risen = bosses(run);
    require(risen.size() == Simulation::leviathan_limit && run.population() > 0, "The third lair fills once clear");
    for (const auto& agent : run.world().agents) {
        if (agent.player()) {
            require(length_squared(agent.position - run.leviathan_home(risen.back()->id)) >=
                    Simulation::leviathan_rise_clearance * Simulation::leviathan_rise_clearance,
                    "No Leviathan rises within leviathan_rise_clearance of a school fish");
        }
    }
    advance(run, Simulation::leviathan_return_ticks * 2, leave);
    require(bosses(run).size() == Simulation::leviathan_limit, "Never more than leviathan_limit Leviathans");
    invariants(run);

    // Caller-built worlds may hold up to leviathan_limit Leviathans, each with its own lair.
    std::vector<Agent> crowd{fish(1, {100, 100})};
    for (AgentId id = 10; id < 10 + Simulation::leviathan_limit + 1; ++id) {
        crowd.push_back(fish(id, {2000.0F * static_cast<float>(id - 9), 3800}, Species::leviathan));
    }
    bool rejected = false;
    try {
        Simulation too_many(World{{8000, 4000}, crowd});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    crowd.pop_back();
    Simulation three(World{{8000, 4000}, crowd});
    require(rejected && three.leviathan_home(10).x == lair.x && three.leviathan_home(11).x == 2000 &&
            three.leviathan_home(12).x == 6000, "World validation allows leviathan_limit Leviathans in separate lairs");
}

void long_running_world() {
    Simulation run(73, {Backend::grid});
    for (unsigned i = 0; i < 800; ++i) {
        const float x = 1220.0F + static_cast<float>(i % 240);
        advance(run, 1, {Vec2{x, 440}, i % 121 == 0});
        invariants(run);
    }
    require(run.tick() == 800, "Active seeded ecology ran the requested interval");
}

void seeded_world() {
    Simulation first(73, {Backend::grid}), repeat(73, {Backend::grid}), distinct(74, {Backend::grid});
    require(first.same_state(repeat) && first.digest() == repeat.digest(), "World and RNG repeat for same seed");
    require(!first.same_state(distinct), "Different seed changes initial world");
    for (unsigned i = 0; i < 720; ++i) {
        const PlayerInput input{Vec2{1280 + static_cast<float>(i % 60), 440}, i % 90 == 20};
        advance(first, 1, input);
        advance(repeat, 1, input);
        require(first.same_state(repeat) && first.digest() == repeat.digest(), "Full seeded replay remains exact");
    }
    require(first.tick() == 720, "Replay must simulate every requested tick");
}

void bite_geometry() {
    const Pose grazer{{0, 0}, {1, 0}, 10};
    const Pose rotating_prey{{23.9997F, 0}, {-0.982F, 0.189F}, 10};
    const Pose facing_grazer{rotating_prey.position, {-1, 0}, 10};
    require(mouth_contact(grazer, grazer, facing_grazer, facing_grazer) &&
            !mouth_contact(grazer, grazer, rotating_prey, rotating_prey), "Contact is exclusive to the final pose");
    require(mouth_contact(grazer, grazer, rotating_prey, facing_grazer), "Check actual swept endpoint");
    const Pose frontal{{18.2F, 0}, {-1, 0}, 10};
    require(mouth_contact(grazer, grazer, frontal, frontal), "Front contact");
    for (const Pose miss : std::array{Pose{{0, 8}, {1, 0}, 10}, Pose{{-10, 0}, {1, 0}, 10},
                                      Pose{{18, 20}, {-1, 0}, 10}}) {
        require(!mouth_contact(grazer, grazer, miss, miss), "Side, tail and off-axis misses");
    }
    require(mouth_contact(grazer, {{65, 0}, {1, 0}, 10},
        {{35, 0}, {-1, 0}, 10}, {{-30, 0}, {-1, 0}, 10}), "Crossing relative motion cannot tunnel");
    const Pose turning{{0, 0}, {0, 1}, 10};
    const Pose turn_prey{{9.8F, 10.2F}, {0, 1}, 3};
    require(!mouth_contact(grazer, grazer, turn_prey, turn_prey) &&
        !mouth_contact(turning, turning, turn_prey, turn_prey) &&
        mouth_contact(grazer, turning, turn_prey, turn_prey), "Rotating mouth sweeps the interior");
    require(std::isfinite(body_distance_squared({}, fish_geometry({{}, {}, 0}))), "Degenerate geometry is finite");
}

void expect_sprint_meal(Simulation& run, Vec2 depot, unsigned reward) {
    for (unsigned attempt = 0; attempt < 70; ++attempt) {
        const unsigned before = run.stamina();
        run.step({depot, true});
        if (run.last_meals().empty()) continue;
        require(run.last_meals().size() == 1 && run.sprinting() && before >= 2,
                "Fixture delivers one meal while sprinting with room in the meter");
        require(run.stamina() == before - 2 + reward, "Meal restores exact stamina after sprint cost");
        return;
    }
    throw std::runtime_error("School did not reach the depot");
}

void feeding_stamina() {
    const Vec2 depot{510, 200};
    for (const bool whole_fish : {false, true}) {
        auto world = fixture();
        if (whole_fish) {
            auto prey = fish(2, depot, Species::shoal);
            prey.paralysis_ticks = 1000;
            world.agents.push_back(prey);
        } else {
            world.food.push_back({depot});
            world.food.push_back({depot + Vec2{40, 0}});
        }
        Simulation run(world);
        advance(run, 60, {Vec2{300, 200}, true});
        require(run.stamina() == 180 && run.feeding_combo() == 0, "Start the encounter below full stamina");
        expect_sprint_meal(run, depot + Vec2{8, 0}, whole_fish ? 30 : 15);
        if (!whole_fish) expect_sprint_meal(run, depot + Vec2{48, 0}, 18);
    }
    Simulation full(feast(1));
    full.step({std::nullopt, true});
    require(full.stamina() == 300, "A meal cannot overfill the meter");
    full.step({std::nullopt, true});
    require(full.stamina() == 298, "Overflow cannot be saved for a later tick");
}

void frenzy_lifecycle() {
    Simulation short_chain(feast(14));
    short_chain.step();
    require(short_chain.feeding_combo() == 14 && !short_chain.frenzied(), "Fourteen meals do not start Frenzy");

    auto world = fixture();
    world.food.resize(14, {{300, 200}, 0, std::nullopt, true, 100, 1});
    world.food.push_back({{300, 200}, 0, std::nullopt, true, 100, 10});
    Simulation run(world, 73, {Backend::grid});
    run.step();
    require(run.feeding_combo() == 15 && run.frenzy() == 300, "The fifteenth meal starts a five-second Frenzy");
    const PlayerInput held{Vec2{300, 202}, true};
    run.step(held);
    require(run.sprinting() && run.stamina() == 300 && run.frenzy() == 299,
            "A further scrap meal keeps the chain but does not extend Frenzy");
    advance(run, 8, held);
    require(run.frenzy() == 291 && run.feeding_combo() == 24,
            "Grazing builds the combo while the countdown keeps running");
    advance(run, 290, held);
    require(run.frenzy() == 1 && run.feeding_combo() == 24 && run.stamina() == 300,
            "Without further meals the countdown runs down without spending stamina");
    run.step(held);
    require(!run.frenzied() && run.feeding_combo() == 0 && run.stamina() == 298,
            "A gap with no meals clears the chain and restores normal sprint cost");
}

void frenzy_sustain() {
    // Grazing alone: plankton meals keep the combo but never extend the countdown.
    {
        auto world = fixture();
        world.hotspots.push_back({{300, 200}, 22, Zone::sunlight});  // delayed plankton reappear on the school
        world.food.resize(15, {{300, 200}, 0, std::nullopt, true, 100, 1});
        for (unsigned meal = 0; meal < 20; ++meal) {
            for (unsigned copy = 0; copy < 4; ++copy) world.food.push_back({{300, 200}, 100 + 100 * meal, 0});
        }
        Simulation run(world, 73, {Backend::grid});
        run.step();
        require(run.frenzied(), "The fifteenth meal starts Frenzy");
        unsigned lasted = 0;
        while (run.frenzied() && lasted < 2000) {
            run.step({Vec2{300, 200}, true});
            ++lasted;
        }
        require(!run.frenzied() && lasted == Simulation::frenzy_duration,
                "Grazing does not stretch Frenzy past its starting duration");
    }
    // Hunting: swallowing a small fish every few tenths of a second sustains Frenzy at its cap
    // for as long as prey keeps coming, far past the starting five seconds.
    {
        World world{{9000, 900}, {fish(1, {300, 200}), fish(2, {280, 215}), fish(3, {280, 185})}};
        world.food.resize(15, {{300, 200}, 0, std::nullopt, true, 100, 1});
        AgentId id = 10;
        for (float x = 420; x < 8600; x += 70) world.agents.push_back(fish(id++, {x, 200}, Species::shrimp));
        Simulation run(world, 73, {Backend::grid});
        run.step();
        require(run.frenzied(), "The fifteenth meal starts Frenzy");
        unsigned frenzied = 0, peak = 0;
        for (unsigned tick = 0; tick < 1500 && run.frenzied(); ++tick) {
            run.step({Vec2{8900, 200}, true});
            require(run.frenzy() <= Simulation::frenzy_max, "The remaining countdown never exceeds its cap");
            peak = std::max(peak, run.frenzy());
            ++frenzied;
        }
        std::cout << "frenzy_sustain hunting: frenzied_ticks=" << frenzied << " peak=" << peak << '\n';
        require(frenzied > Simulation::frenzy_duration + Simulation::frenzy_max,
                "Steady fish meals keep Frenzy going well past its starting duration");
    }
}

void frenzy_defense() {
    // Both hunters are already committed to a lunge when the school enters Frenzy.
    for (const float size : {18.0F, 24.0F}) {
        auto hunter = fish(7, {326, 200}, Species::shallow_hunter, size);
        hunter.facing = {-1, 0};
        hunter.attack = {AttackPhase::windup, 2, {-1, 0}, 1};
        auto world = fixture();
        world.hotspots.push_back({{300, 200}, 22, Zone::sunlight});  // delayed plankton reappear on the school
    world.food.resize(15, {{300, 200}, 0, std::nullopt, true, 100, 1});
        world.agents.push_back(hunter);
        Simulation run(world);
        run.step();
        require(run.frenzied() && run.find_agent(7)->attack.phase == AttackPhase::windup,
                "The school reaches Frenzy before the directed lunge");
        run.step({Vec2{350, 200}, true});
        require(run.frenzied(), "The lunge resolves inside the active window");
        if (size == 18) {
            require(run.statistics().losses == 0 && run.find_agent(7)->attack.phase == AttackPhase::lunge,
                    "A committed yellow lunge cannot consume a frenzied fish");
            const auto bite = std::ranges::find_if(run.last_bites(), [](const BiteEvent& event) {
                return event.attacker == 1 && event.victim == 7;
            });
            require(bite != run.last_bites().end(), "The school can sprint into yellow prey");
            near(bite->damage, 14 * .022F * 4, "The frenzied sprint bite does four times ordinary damage");
        } else {
            require(run.statistics().losses == 1 && !run.find_agent(1), "A red lunge remains lethal in Frenzy");
        }
    }
    auto world = feast(15);
    auto hunter = fish(7, {355, 200}, Species::shallow_hunter, 18);
    hunter.sated_ticks = 1;
    hunter.meal_position = {290, 200};
    world.agents.push_back(hunter);
    Simulation run(world);
    advance(run, 2);
    const auto* avoiding = run.find_agent(7);
    require(run.frenzied() && avoiding && avoiding->motion == Motion::fleeing &&
            avoiding->pursuit == 0 && avoiding->velocity.x > 0,
            "An uncommitted yellow predator turns away instead of starting a hunt");
}

void burst_trait() {
    // Burst arrives with level six: one large pile of short-lived scraps pays for five levels.
    auto world = fixture();
    for (unsigned slot = 0; slot < 5000; ++slot) {
        world.food.push_back({{300, 200}, 0, std::nullopt, true, 60, 1});
    }
    world.food.push_back({{455, 200}});
    for (unsigned slot = 0; slot < 14; ++slot) world.food.push_back({{645, 200}});
    Simulation run(world, 73);
    advance(run, 5);
    require(run.level() == 6 && run.statistics().upgrades.back() == Upgrade::burst &&
            run.effects().feed_gain == 1.25F && run.effects().frenzy_bonus == 90 &&
            run.effects().sprint_capacity == 300,
            "Burst adds duration and meal strength, preserving the stamina capacity");
    advance(run, run.frenzy(), {Vec2{300, 200}});
    advance(run, 50, {Vec2{300, 200}, true});
    expect_sprint_meal(run, {465, 200}, 18);
    for (unsigned tick = 0; tick < 120 && !run.frenzied(); ++tick) {
        run.step({Vec2{650, 200}, true});
    }
    require(run.frenzy() == 390, "A new chain with Burst starts at 6.5 seconds");
}

struct Test {
    std::string_view name;
    void (*run)();
};

constexpr std::array tests{
    Test{"simulation_tick", simulation_tick}, Test{"vector_math", vector_math},
    Test{"world_bounds", world_bounds},
    Test{"portable_trigonometry", portable_trigonometry},
    Test{"player_movement", player_movement}, Test{"brute_force_neighbors", brute_force_neighbors},
    Test{"boids_forces", boids_forces_test}, Test{"schooling_tick", schooling_tick},
    Test{"foraging_tether", foraging_tether}, Test{"feeding_contention", feeding_contention},
    Test{"food_regeneration", food_regeneration}, Test{"exact_ratios", exact_ratios}, Test{"long_shot_bites", long_shot_bites}, Test{"health_capacity", health_capacity},
    Test{"cooperative_combat", cooperative_combat}, Test{"swallow_contention", swallow_contention},
    Test{"wild_food_chain", wild_food_chain}, Test{"lethal_predation", lethal_predation},
    Test{"predator_targeting", predator_targeting}, Test{"wild_responses", wild_responses},
    Test{"predator_lunge", predator_lunge}, Test{"leviathan_lunge", leviathan_lunge},
    Test{"pack_hunt", pack_hunt},
    Test{"species_signatures", species_signatures},
    Test{"sprint_stamina", sprint_stamina}, Test{"spread_transition", spread_transition},
    Test{"predator_digestion", predator_digestion}, Test{"opening_nursery", opening_nursery},
    Test{"sprint_bite", sprint_bite}, Test{"unfed_school_survives", unfed_school_survives},
    Test{"automatic_birth", automatic_birth},
    Test{"birth_cap", birth_cap}, Test{"school_capacity_scaling", school_capacity_scaling},
    Test{"school_capacity_growth_beyond_thirty", school_capacity_growth_beyond_thirty}, Test{"large_school_moves", large_school_moves}, Test{"growth_and_size", growth_and_size},
    Test{"growth_diminishes", growth_diminishes},
    Test{"feeding_combo", feeding_combo},
    Test{"school_spacing", school_spacing},
    Test{"wild_wall_turns", wild_wall_turns},
    Test{"trait_effects", trait_effects}, Test{"ocean_zones", ocean_zones},
    Test{"wildlife_replenishment", wildlife_replenishment}, Test{"ocean_basin", ocean_basin}, Test{"school_follows_canyon", school_follows_canyon}, Test{"school_rests_on_wall", school_rests_on_wall}, Test{"hotspot_layout", hotspot_layout},
    Test{"hotspot_patrol", hotspot_patrol}, Test{"leviathan_crowding", leviathan_crowding}, Test{"victory_and_continuation", victory_and_continuation},
    Test{"leviathan_return", leviathan_return},
    Test{"ecology_resources", ecology_resources},
    Test{"long_running_world", long_running_world}, Test{"seeded_world", seeded_world},
    Test{"bite_geometry", bite_geometry},
    Test{"feeding_stamina", feeding_stamina}, Test{"frenzy_lifecycle", frenzy_lifecycle}, Test{"frenzy_sustain", frenzy_sustain},
    Test{"frenzy_defense", frenzy_defense}, Test{"burst_trait", burst_trait},
};
}  // namespace

int main(int argc, char** argv) {
    bool found = false;
    for (const auto& test : tests) {
        if (argc > 1 && std::string_view(argv[1]) != test.name) continue;
        found = true;
        try {
            test.run();
        } catch (const std::exception& error) {
            std::cerr << test.name << ": " << error.what() << '\n';
            return 1;
        }
    }
    return found ? 0 : 2;
}
