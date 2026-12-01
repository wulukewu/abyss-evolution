#include "abyss/simulation.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string_view>

namespace {

using namespace abyss;

enum class Stage { nursery, hunt, harvest, gather, crossing, midnight };
constexpr std::array stage_names{"nursery", "hunt", "harvest", "gather", "crossing", "midnight"};

const Food* nearest_food(const World& world, Vec2 origin, Zone zone, float radius) {
    const Food* best = nullptr;
    double distance = static_cast<double>(radius) * radius;
    for (const Food& food : world.food) {
        const double squared = length_squared(food.position - origin);
        if (food.active() && zone_at(world.depth_at(food.position)) == zone && squared < distance) {
            best = &food;
            distance = squared;
        }
    }
    return best;
}

const Agent* nearest_prey(const World& world, const Agent& leader) {
    const Agent* best = nullptr;
    double distance = 345.0 * 345.0;
    for (const Agent& agent : world.agents) {
        const auto squared = length_squared(agent.position - leader.position);
        if (agent.species == Species::schooling_fish && agent.body_size >= 12.5F &&
            agent.alive() && squared < distance) {
            distance = squared;
            best = &agent;
        }
    }
    return best;
}

Vec2 avoid_predators(const World& world, const Agent& leader, Vec2 target) {
    const Agent* nearest = nullptr;
    double distance = 98.0 * 98.0;
    for (const Agent& agent : world.agents) {
        const auto squared = length_squared(agent.position - leader.position);
        if ((agent.species == Species::hunter || agent.species == Species::apex_predator) &&
            agent.alive() && squared < distance) {
            distance = squared;
            nearest = &agent;
        }
    }
    if (!nearest) {
        return target;
    }
    const Vec2 escape = normalized(leader.position - nearest->position);
    return {std::clamp(leader.position.x + escape.x * 105.0F, 30.0F, world.size.x - 30.0F),
            std::clamp(leader.position.y + escape.y * 105.0F, 30.0F, world.size.y - 30.0F)};
}

bool run(std::uint32_t seed, float corridor, Execution execution) {
    Simulation sim(seed, execution);
    std::optional<Simulation> oracle;
    if (execution.backend != Backend::brute) oracle.emplace(seed);
    const auto command = [&](auto apply) {
        const bool accepted = apply(sim);
        if (oracle && (apply(*oracle) != accepted || !sim.same_state(*oracle))) {
            throw std::runtime_error("Backend command diverged at tick " + std::to_string(sim.tick()));
        }
        return accepted;
    };
    if (sim.population() != 1 || !sim.leader()) {
        std::cerr << "Normal start must have one live leader\n";
        return false;
    }
    Stage stage = Stage::nursery;
    Stage last_stage = stage;
    AgentId prey_id = 0;
    std::uint64_t phase_start = 0;
    std::uint64_t victory = 0;
    std::uint32_t longest_midnight_streak = 0;
    std::size_t peak_population = 1;
    std::size_t previous_population = 1;
    unsigned evasions = 0;
    unsigned upgrades = 0;
    std::set<AgentId> cohort_biters;
    std::set<AgentId> cohort_eaters;
    std::cout << "seed=" << seed << " corridor=" << corridor
              << " strategy=shallow-plankton/metabolism+adaptation/ordered-hunt/scavenge/regroup-dive/share-deep-patches\n";
    constexpr std::uint64_t limit = 9600;
    while (sim.tick() < limit && sim.leader()) {
        while (!sim.evolution_options().empty()) {
            const Upgrade choice = upgrades == 0 ? Upgrade::metabolism : Upgrade::depth_adaptation;
            if (!command([&](Simulation& world) { return world.choose_upgrade(choice); })) {
                std::cerr << "Scripted evolution was unavailable at tick " << sim.tick() << '\n';
                return false;
            }
            ++upgrades;
            std::cout << "tick=" << sim.tick() << " evolution=" << upgrade_info(choice).name << '\n';
        }
        const Agent& leader = *sim.leader();
        const World& world = sim.world();
        const Vec2 position = leader.position;
        Vec2 aim = position;
        bool regroup = false;
        const auto elapsed = sim.tick() - phase_start;
        if (stage == Stage::hunt) {
            if (!sim.find_agent(prey_id)) {
                stage = Stage::harvest;
                phase_start = sim.tick();
            } else if (!sim.attack_target() || elapsed > 420) {
                command([](Simulation& world) { world.clear_attack(); return true; });
                prey_id = 0;
                stage = Stage::nursery;
            }
        }
        if (stage == Stage::harvest && sim.tick() - phase_start > 160) {
            stage = Stage::nursery;
            if (cohort_eaters.size() < 2) {
                prey_id = 0;
            }
        }
        if (stage == Stage::nursery && sim.population() >= 5 && upgrades == 2) {
            if (cohort_eaters.size() >= 2 || sim.tick() > 2400) {
                command([](Simulation& world) { world.set_reproduction_enabled(false); return true; });
                stage = Stage::gather;
            } else if (const Agent* prey = nearest_prey(world, leader);
                       prey && command([&](Simulation& run) { return run.order_attack(prey->id); })) {
                cohort_biters.clear();
                cohort_eaters.clear();
                prey_id = prey->id;
                phase_start = sim.tick();
                stage = Stage::hunt;
            }
        }
        if (stage == Stage::gather && std::abs(position.x - corridor) < 30.0F) {
            stage = Stage::crossing;
        }
        if (stage == Stage::crossing && world.depth_at(position) >= 0.75F) {
            stage = Stage::midnight;
        }
        if (stage != last_stage) {
            std::cout << "tick=" << sim.tick() << " stage=" << stage_names[static_cast<std::size_t>(stage)]
                      << " population=" << sim.population() << " target=" << prey_id << '\n';
            last_stage = stage;
        }
        switch (stage) {
        case Stage::nursery:
            if (const auto* food = nearest_food(world, position, Zone::sunlight, 2000.0F)) aim = food->position;
            break;
        case Stage::hunt:
            if (const auto* prey = sim.find_agent(prey_id)) aim = prey->position;
            break;
        case Stage::harvest:
            for (const Carcass& carcass : world.carcasses) {
                if (carcass.source == prey_id) aim = carcass.position;
            }
            break;
        case Stage::gather:
        case Stage::crossing: {
            const Vec2 destination{corridor, world.size.y * (stage == Stage::gather ? 0.30F : 0.77F)};
            aim = position + limited(destination - position, 62.0F);
            regroup = true;
            break;
        }
        case Stage::midnight: {
            const bool nearby_hungry = std::ranges::any_of(world.agents, [&](const Agent& member) {
                return member.colony == player_colony && member.id != leader.id && member.energy < 48.0F &&
                    length_squared(member.position - position) < 155.0 * 155.0;
            });
            if (const auto* food = nearest_food(world, position, Zone::midnight, 275.0F);
                food && (leader.energy < 85.0F || nearby_hungry)) {
                // Approach rather than eat the next patch if the leader is already full.
                aim = leader.energy < 80.0F ? food->position
                    : food->position + normalized(position - food->position) * 45.0F;
            } else {
                const auto angle = static_cast<float>(sim.tick()) * 0.004F;
                aim = {corridor + 170.0F * std::sin(angle), world.size.y * 0.79F + 68.0F * std::cos(angle)};
            }
            aim = position + limited(aim - position, 54.0F);
            break;
        }
        }
        if (stage != Stage::hunt) {
            const Vec2 escape = avoid_predators(world, leader, aim);
            if (escape != aim) ++evasions;
            aim = escape;
        }
        const auto before = sim.tick();
        const PlayerInput input{aim, false, regroup};
        sim.step(input);
        if (oracle) {
            oracle->step(input);
            if (!sim.same_state(*oracle)) {
                std::cerr << "Backend state diverged at tick " << sim.tick() << " digest=" << sim.digest()
                          << " brute=" << oracle->digest() << '\n';
                return false;
            }
        }
        if (sim.tick() != before + 1) {
            std::cerr << "Simulation did not advance at tick " << before << '\n';
            return false;
        }
        peak_population = std::max(peak_population, sim.population());
        longest_midnight_streak = std::max(longest_midnight_streak, sim.progress().midnight_ticks);
        if (sim.population() != previous_population) {
            previous_population = sim.population();
            std::cout << "tick=" << sim.tick() << " population=" << previous_population << '\n';
        }

        for (const BiteEvent& bite : sim.last_bites()) {
            const Agent* attacker = sim.find_agent(bite.attacker);
            if (bite.victim == prey_id && attacker && attacker->colony == player_colony) {
                cohort_biters.insert(bite.attacker);
                std::cout << "tick=" << sim.tick() << " hunt=" << prey_id << " bite=" << bite.attacker << '\n';
            }
        }
        for (const ScavengeEvent& meal : sim.last_scavenges()) {
            const Agent* eater = sim.find_agent(meal.eater);
            if (eater && eater->colony == player_colony && meal.source == prey_id) {
                cohort_eaters.insert(meal.eater);
                std::cout << "tick=" << sim.tick() << " carcass=" << prey_id << " eater=" << meal.eater
                          << " energy=" << meal.energy << '\n';
            }
        }
        if (victory == 0 && sim.progress().reached(Milestone::deep_survival)) {
            victory = sim.tick();
            std::cout << "tick=" << victory << " victory population=" << sim.population() << '\n';
        }
        if (victory != 0 && sim.tick() >= victory + 120) break;
    }
    const bool passed = victory != 0 && !sim.game_over() && sim.tick() >= victory + 120 &&
        peak_population >= 5 && upgrades == 2 &&
        sim.progress().reached(Milestone::first_birth) && sim.progress().reached(Milestone::twilight) &&
        !cohort_biters.empty() && cohort_eaters.size() >= 2;
    const auto continued_ticks = victory ? sim.tick() - victory : 0;
    const char* outcome = sim.game_over() ? "extinction" : victory ? "victory" : "timeout";
    std::cout << "final_tick=" << sim.tick() << " peak_population=" << peak_population
              << " biters=" << cohort_biters.size() << " eaters=" << cohort_eaters.size()
              << " evasion_ticks=" << evasions << " result=" << outcome
              << " regression=" << (passed ? "pass" : "fail") << '\n';
    std::cout << "upgrades=" << upgrades << " longest_midnight_streak=" << longest_midnight_streak
              << '/' << Simulation::survival_ticks << " victory_tick=" << victory
              << " continued_ticks=" << continued_ticks << '\n';
    return passed;
}

template<class T>
bool parse(const char* value, T& out) {
    const std::string_view text(value);
    const auto [end, status] = std::from_chars(text.data(), text.data() + text.size(), out);
    return status == std::errc{} && end == text.data() + text.size();
}

}  // namespace

int main(int argc, char** argv) try {
    std::uint32_t seed = abyss::Simulation::default_seed;
    int corridor = 2100;
    const auto backend = argc >= 4 ? abyss::parse_backend(argv[3]) : std::optional{abyss::Backend::brute};
    std::size_t workers = 0;
    if (argc > 5 || (argc >= 2 && !parse(argv[1], seed)) || !backend ||
        (argc >= 3 && (!parse(argv[2], corridor) || corridor < 150 || corridor > 2250)) ||
        (argc == 5 && (!parse(argv[4], workers) || workers < 1 || workers > 64 ||
                       backend != abyss::Backend::parallel))) {
        std::cerr << "Usage: abyss_playthrough [seed [corridor-X [brute|grid|parallel [workers]]]]\n";
        return 2;
    }
    return run(seed, static_cast<float>(corridor), {*backend, 128.0F, workers}) ? 0 : 1;
} catch (const std::exception& error) {
    std::cerr << "abyss_playthrough: " << error.what() << '\n';
    return 1;
}
