#include "abyss/basin.hpp"
#include "abyss/simulation.hpp"
#include "abyss/portable_math.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
using namespace abyss;

constexpr unsigned deadline = 43'200;
constexpr unsigned continuation = 240;
constexpr unsigned fastest_victory = 18'000;
constexpr unsigned slowest_victory = 25'200;
constexpr unsigned survival_ticks = 3600;
constexpr std::size_t minimum_patrol_level_ups = 4;
// Patrol danger is judged on a wider sample than the five survival seeds, whose loss totals swing
// with small rule changes. Baseline: main at 7dddb71 lost 259 fish over seeds 1000-1029 on this
// route (8.63 per seed, no zero-loss seed); a revision must keep at least 90% of that danger and
// at most three zero-loss seeds (owner decision 2026-12-06, docs/PHASE_7.md 7G).
constexpr std::uint32_t danger_first_seed = 1000;
constexpr std::size_t danger_seeds = 30;
constexpr std::size_t minimum_danger_losses = 233;
constexpr std::size_t maximum_zero_loss_seeds = 3;
constexpr std::size_t minimum_compact_lunge_losses = 1;
constexpr unsigned maximum_evaded_loss_percent = 50;
constexpr std::array survival_seeds{20261130u, 73u, 42u, 1729u, 314159u};

/// The scripted novice route: target relative to the school's start for one tick.
Vec2 novice_target(std::string_view strategy, const Simulation& run, Vec2 start, unsigned tick) {
    Vec2 target = start;
    if (strategy == "circle") {
        const float angle = static_cast<float>(tick) * 0.006F;
        const auto heading = portable_math::sin_cos(angle);
        target = start + Vec2{160 * static_cast<float>(heading.cos), 120 * static_cast<float>(heading.sin)};
    } else if (strategy == "patrol") {
        const bool outbound = (tick / 430) % 2 == 0;
        target = start + (outbound ? Vec2{1000, 470} : Vec2{-430, 80});
    } else if (strategy == "dive") {
        // Enter Twilight and return on a fixed schedule, without reading predators or food.
        target.y = tick < 1500 ? run.world().size.y * 0.27F : start.y;
    } else if (strategy != "still") {
        throw std::invalid_argument("Unknown novice strategy");
    }
    return target;
}

/// Fish of the school eaten on the patrol route in one seed's opening (stops early on extinction).
std::size_t patrol_losses(std::uint32_t seed) {
    Simulation run(seed, {Backend::grid});
    const auto start = run.school_center();
    std::size_t eaten = 0;
    for (unsigned tick = 0; tick < survival_ticks && !run.game_over(); ++tick) {
        while (!run.evolution_options().empty()) {
            if (!run.choose_upgrade(run.evolution_options().front())) throw std::runtime_error("Upgrade rejected");
        }
        run.step({novice_target("patrol", run, start, tick)});
        eaten += std::ranges::count_if(run.last_deaths(), [](const DeathEvent& death) {
            return death.species == Species::player;
        });
    }
    return eaten;
}

/// Patrol danger over the wider seed sample, run on independent simulations in parallel.
void patrol_danger() {
    std::vector<std::size_t> losses(danger_seeds);
    const std::size_t workers = std::clamp<std::size_t>(std::thread::hardware_concurrency(), 1, 8);
    std::vector<std::thread> pool;
    for (std::size_t worker = 0; worker < workers; ++worker) {
        pool.emplace_back([&losses, worker, workers] {
            for (std::size_t i = worker; i < danger_seeds; i += workers) {
                losses[i] = patrol_losses(danger_first_seed + static_cast<std::uint32_t>(i));
            }
        });
    }
    for (auto& thread : pool) thread.join();
    std::size_t total = 0, zero = 0;
    for (std::size_t i = 0; i < danger_seeds; ++i) {
        std::cout << "danger seed=" << danger_first_seed + i << " eaten=" << losses[i] << '\n';
        total += losses[i];
        zero += losses[i] == 0;
    }
    std::cout << "danger total=" << total << " zero_loss_seeds=" << zero << std::endl;
    if (total < minimum_danger_losses) throw std::runtime_error("Patrol danger fell below 90% of the baseline");
    if (zero > maximum_zero_loss_seeds) throw std::runtime_error("Too many patrol seeds lost no fish");
}

void novice(std::string_view strategy) {
    std::size_t level_ups = 0;
    std::size_t total_losses = 0;
    bool survived = true;
    for (auto seed : survival_seeds) {
        Simulation run(seed, {Backend::grid});
        const auto start = run.school_center();
        std::size_t lowest = run.population();
        std::size_t eaten = 0;
        std::uint64_t first_level_up = 0;
        for (unsigned tick = 0; tick < survival_ticks; ++tick) {
            while (!run.evolution_options().empty()) {
                if (!run.choose_upgrade(run.evolution_options().front())) throw std::runtime_error("Upgrade rejected");
            }
            run.step({novice_target(strategy, run, start, tick)});
            if (first_level_up == 0 && run.level() >= 2) first_level_up = run.tick();
            eaten += std::ranges::count_if(run.last_deaths(), [](const DeathEvent& death) {
                return death.species == Species::player;
            });
            lowest = std::min(lowest, run.population());
            if (run.game_over()) break;
        }
        std::cout << "strategy=" << strategy << " seed=" << seed << " tick=" << run.tick()
                  << " min_school=" << lowest << " survivors=" << run.population() << " eaten=" << eaten
                  << " first_level_up_tick=" << first_level_up << std::endl;
        level_ups += first_level_up != 0;
        total_losses += eaten;
        if (run.game_over() || run.tick() != survival_ticks ||
            (strategy == "dive" && !run.progress().reached(Milestone::twilight))) {
            survived = false;
        }
    }
    if (!survived) throw std::runtime_error("Novice school did not survive or complete the requested route");
    if (strategy == "patrol" && level_ups < minimum_patrol_level_ups) {
        throw std::runtime_error("At least four patrol seeds must reach level 2 by 3600 ticks");
    }
    if (strategy == "patrol") {
        std::cout << "survival seeds total_losses=" << total_losses << std::endl;
        patrol_danger();
    }
}

std::size_t lunge_encounter(std::uint32_t seed, bool dodge, bool pack) {
    const float offset = static_cast<float>(seed % 13) - 6;
    const Vec2 anchor{430, 420 + offset};
    World world{{1000, 1000}, {}};
    for (AgentId id = 1; id <= 6; ++id) {
        const Vec2 formation{(static_cast<int>(id % 3) - 1) * 6.0F, (id < 4 ? -1.0F : 1.0F) * 6};
        world.agents.push_back({id, Species::player, anchor + formation});
    }
    world.agents.push_back({7, Species::barracuda, {anchor.x - 79, anchor.y}, {}, 42});
    if (pack) {
        world.agents.back().pursuit = 1;
        world.agents.push_back({8, Species::barracuda, {anchor.x - 110, anchor.y + 100}, {}, 42});
    }
    Simulation run(std::move(world), seed, {Backend::grid});
    std::optional<Vec2> escape;
    bool spread = false;
    bool warned = false;
    bool saw_pack = false;
    std::size_t lost = 0;
    for (unsigned tick = 0; tick < 100 && !run.game_over(); ++tick) {
        const auto* hunter = run.find_agent(7);
        saw_pack |= hunter && hunter->pack_leader != 0;
        if (saw_pack) spread = false;
        if (hunter && hunter->attack.phase == AttackPhase::windup) {
            warned = true;
            if (dodge && !escape) {
                const auto direction = hunter->attack.heading;
                escape = run.school_center() + Vec2{direction.y, -direction.x} * 300.0F;
                spread = hunter->pack_leader == 0;
            }
        }
        run.step({escape.value_or(anchor), escape.has_value(), spread});
        lost += std::ranges::count_if(run.last_deaths(), [](const DeathEvent& death) {
            return death.species == Species::player;
        });
    }
    if (!warned) throw std::runtime_error("Evasion encounter must visibly telegraph an attack");
    if (saw_pack != pack) throw std::runtime_error("Evasion encounter must exercise the expected pack formation");
    return lost;
}

void evasion(bool pack) {
    std::size_t compact_losses = 0;
    std::size_t dodge_losses = 0;
    for (const auto seed : survival_seeds) {
        const auto compact = lunge_encounter(seed, false, pack);
        const auto dodge = lunge_encounter(seed, true, pack);
        if (compact < minimum_compact_lunge_losses) throw std::runtime_error("Ignoring a telegraph must cost fish");
        std::cout << "evasion seed=" << seed << " encounter=" << (pack ? "pack" : "solo")
                  << " compact_losses=" << compact << " dodge_losses=" << dodge << '\n';
        compact_losses += compact;
        dodge_losses += dodge;
    }
    if (dodge_losses * 100 > compact_losses * maximum_evaded_loss_percent) {
        throw std::runtime_error("Reading telegraphs must cut matched encounter losses by at least half");
    }
}

/// Steer like a player in the basin: head straight for the target when open water allows it,
/// otherwise follow the middle of the open water up or down toward the target's depth (this is
/// how the scripted school descends the winding abyss canyon instead of pressing into rock).
Vec2 navigable(const World& world, Vec2 from, Vec2 to) {
    if (!world.basin) return to;
    bool clear = true;
    for (int i = 1; i <= 16 && clear; ++i) clear = inside_basin(world, from + (to - from) * (i / 16.0F), 30.0F);
    if (clear) return to;
    float step = std::clamp(to.y - from.y, -900.0F, 900.0F);
    if (std::abs(step) < 300.0F) step = to.y < from.y ? -600.0F : 600.0F;
    const float y = std::clamp(from.y + step, 0.0F, world.size.y);
    const auto span = basin_span(world, y);
    return {(span.left + span.right) * 0.5F, y};
}

class Controller {
public:
    PlayerInput input(const Simulation& run) {
        const Vec2 center = run.school_center();
        const auto& world = run.world();
        if (!run.won() && run.level() == Simulation::max_level && run.population() >= 10) {
            for (const auto& fish : world.agents) {
                if (fish.species == Species::leviathan) {
                    return {navigable(world, center, fish.position + fish.velocity * 0.17F)};
                }
            }
        }

        const Zone hunting_band = run.level() <= 2 ? Zone::sunlight : run.level() <= 5 ? Zone::twilight
                                                                                      : Zone::midnight;
        const auto& band = zone_parameters(hunting_band);
        const float size = run.body_size();
        if (run.tick() % 15 == 0 || !target_) {
            double best_score = std::numeric_limits<double>::infinity();
            const auto consider = [&](Vec2 point, float reward, AgentId prey = 0) {
                const double distance = std::sqrt(length_squared(point - center));
                if (distance > best_score * reward) return;
                double danger = 0;
                if (run.population() < 8) {
                    for (const auto& hunter : world.agents) {
                        if (hunter.player() || hunter.body_size <= size || hunter.sated_ticks != 0 ||
                            (run.population() >= 3 && hunter.body_size < size * 2) ||
                            species_parameters(hunter.species).diet == Diet::peaceful) continue;
                        const double gap = length_squared(hunter.position - point);
                        if (gap < 135.0 * 135.0) danger += 320;
                    }
                }
                const double score = (distance + danger + 25) / reward;
                if (score < best_score) {
                    best_score = score;
                    target_ = point;
                    prey_ = prey;
                }
            };
            target_.reset();
            for (const auto& food : world.food) {
                const auto zone = zone_at(world.depth_at(food.position));
                if (!food.active() || (zone != hunting_band && run.level() < Simulation::max_level)) continue;
                consider(food.position, run.level() <= 2 ? 1.1F : 0.55F);
            }
            for (const auto& fish : world.agents) {
                if (fish.player() || fish.species == Species::leviathan) continue;
                const auto relation = food_relation(size, fish.body_size);
                if (relation == FoodRelation::danger ||
                    (fish.body_size > size && run.population() < 8)) continue;
                const float ratio = std::min(1.0F, fish.body_size / (0.8F * size));
                const float benefit = 0.5F + fish.body_size * ratio * ratio * 0.11F;
                const float habitat = zone_at(world.depth_at(fish.position)) == hunting_band ? 1.0F : 0.45F;
                const float shoal = run.level() == 1 && fish.species == Species::shoal ? 1.5F : 1.0F;
                consider(fish.position, benefit * habitat * shoal * (fish.id == prey_ ? 1.15F : 1.0F), fish.id);
            }
        }
        if (prey_) {
            if (const Agent* prey = run.find_agent(prey_)) {
                target_ = prey->position + prey->velocity * 0.18F;
            } else {
                target_.reset();
                prey_ = 0;
            }
        }
        const Vec2 destination = navigable(world, center, target_.value_or(Vec2{world.size.x * 0.5F,
                                                       world.size.y * (band.top + band.bottom) * 0.5F}));
        return {destination, (run.sprinting() || run.stamina() > 180) &&
            length_squared(destination - center) > 430.0 * 430.0};
    }

private:
    std::optional<Vec2> target_;
    AgentId prey_ = 0;
};

void require(bool condition, const char* message, const Simulation& run) {
    if (!condition) throw std::runtime_error(std::string(message) + " at tick " + std::to_string(run.tick()) +
        ", level " + std::to_string(run.level()) + ", population " + std::to_string(run.population()) +
        ", growth " + std::to_string(run.growth()) + ", position " + std::to_string(run.school_center().x) +
        "," + std::to_string(run.school_center().y));
}

void play(std::uint32_t seed, std::optional<Backend> backend, std::size_t workers, unsigned prefix = 0,
          unsigned digest_interval = 0) {
    std::vector<Simulation> runs;
    if (digest_interval != 0) {
        // The CTest playthrough separately proves that Grid matches both other backends.
        runs.emplace_back(seed, Execution{Backend::grid});
    } else {
        runs.emplace_back(seed);
        if (!backend || *backend == Backend::grid) runs.emplace_back(seed, Execution{Backend::grid});
        if (!backend || *backend == Backend::parallel) {
            runs.emplace_back(seed, Execution{Backend::parallel, 128, workers});
        }
    }
    auto& run = runs.front();
    const auto trace = [&] {
        if (digest_interval != 0 && (run.tick() % digest_interval == 0 || run.won() || run.game_over())) {
            std::cout << "seed=" << seed << " tick=" << run.tick() << " digest=" << run.digest() << '\n';
        }
    };
    const auto compare = [&] {
        for (std::size_t i = 1; i < runs.size(); ++i) {
            require(run.same_state(runs[i]), "Backend disagrees with brute", run);
        }
    };
    compare();
    trace();
    Controller controller;
    std::uint64_t victory = 0;
    std::size_t peak = run.population();
    while (run.tick() < deadline + continuation) {
        while (!run.evolution_options().empty()) {
            const auto options = run.evolution_options();
            auto upgrade = options.front();
            for (const auto preferred : {Upgrade::tight_school, Upgrade::swift_fins, Upgrade::fertile}) {
                if (std::ranges::find(options, preferred) != options.end()) {
                    upgrade = preferred;
                    break;
                }
            }
            for (auto& backend_run : runs) require(backend_run.choose_upgrade(upgrade), "Evolution rejected", backend_run);
            compare();
        }
        const auto input = controller.input(run);
        const auto previous_tick = run.tick();
        for (auto& backend_run : runs) backend_run.step(input);
        require(run.tick() == previous_tick + 1, "Simulation must advance each tick", run);
        compare();
        trace();
        require(!run.game_over(), "School went extinct", run);
        if (prefix != 0 && run.tick() == prefix) {
            std::cout << "seed=" << seed << " exact_prefix_ticks=" << prefix << " backends=" << runs.size() << '\n';
            return;
        }
        peak = std::max(peak, run.population());
        if (run.won() && victory == 0) {
            victory = run.tick();
            if (digest_interval != 0) std::cout << "seed=" << seed << " victory_tick=" << victory << '\n';
            require(run.level() == Simulation::max_level, "Won before reaching maximum level", run);
            require(std::ranges::any_of(run.last_deaths(), [](const auto& death) {
                return death.species == Species::leviathan;
            }), "Victory needs a Leviathan kill", run);
        }
        if (victory && run.tick() >= victory + continuation) break;
        if (!victory && run.tick() >= deadline) break;
    }
    require(victory != 0 && victory <= deadline, "No victory", run);
    require(victory >= fastest_victory && victory <= slowest_victory, "Victory outside the 5–7 minute target", run);
    require(run.tick() == victory + continuation, "Post-victory simulation did not advance", run);
    for (const auto milestone : {Milestone::first_birth, Milestone::first_evolution, Milestone::twilight,
                                 Milestone::midnight, Milestone::first_swarm, Milestone::victory}) {
        require(run.progress().reached(milestone), milestone_name(milestone), run);
    }
    for (const auto& backend_run : runs) {
        const auto name = backend_run.execution().backend;
        if (backend && *backend != name) continue;
        std::cout << "seed=" << seed << " backend=" << backend_names[static_cast<std::size_t>(name)]
                  << " victory_tick=" << victory << " continued_to=" << backend_run.tick()
                  << " peak_school=" << peak << " survivors=" << backend_run.population() << '\n';
    }
}

std::uint32_t number(std::string_view argument) {
    unsigned value{};
    const auto end = argument.data() + argument.size();
    const auto result = std::from_chars(argument.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end) throw std::invalid_argument("Invalid number");
    return value;
}
}  // namespace

int main(int argc, char** argv) try {
    if (argc == 2 && std::string_view(argv[1]) == "--evasion") {
        evasion(false);
        evasion(true);
        return 0;
    }
    if (argc == 3 && std::string_view(argv[1]) == "--novice") {
        novice(argv[2]);
        return 0;
    }
    if ((argc == 3 || argc == 4) && std::string_view(argv[1]) == "--trace-grid") {
        const unsigned interval = argc == 4 ? number(argv[3]) : 1;
        if (interval == 0) throw std::invalid_argument("Digest interval must be positive");
        play(number(argv[2]), abyss::Backend::grid, 0, 0, interval);
        return 0;
    }
    if (argc > 5 || (argc > 1 && std::string_view(argv[1]) == "--trace-grid")) {
        throw std::invalid_argument("Usage: abyss_playthrough [seed [backend|all [workers [prefix]]]]"
                                    " | --trace-grid seed [interval] | --novice strategy");
    }
    const auto seed = argc > 1 ? number(argv[1]) : abyss::Simulation::default_seed;
    const bool all = argc > 2 && std::string_view(argv[2]) == "all";
    const auto backend = argc > 2 ? abyss::parse_backend(argv[2]) : abyss::Backend::brute;
    if (!all && !backend) throw std::invalid_argument("Invalid backend");
    play(seed, backend, argc > 3 ? number(argv[3]) : 0, argc > 4 ? number(argv[4]) : 0);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
