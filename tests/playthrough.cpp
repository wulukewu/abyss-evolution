#include "abyss/simulation.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
using namespace abyss;

constexpr unsigned deadline = 43'200;
constexpr unsigned continuation = 240;
constexpr unsigned fastest_victory = 14'400;
constexpr unsigned slowest_victory = 21'600;
constexpr unsigned survival_ticks = 3600;
constexpr std::array survival_seeds{20261130u, 73u, 42u, 1729u, 314159u};

void novice(std::string_view strategy) {
    for (auto seed : survival_seeds) {
        Simulation run(seed, {Backend::grid});
        const auto start = run.school_center();
        std::size_t lowest = run.population();
        for (unsigned tick = 0; tick < survival_ticks; ++tick) {
            while (!run.evolution_options().empty()) {
                if (!run.choose_upgrade(run.evolution_options().front())) throw std::runtime_error("Upgrade rejected");
            }
            Vec2 target = start;
            if (strategy == "circle") {
                const float angle = static_cast<float>(tick) * 0.006F;
                target = start + Vec2{160 * std::cos(angle), 120 * std::sin(angle)};
            } else if (strategy == "patrol") {
                target.x += (tick / 430) % 2 == 0 ? 1000 : -430;
            } else if (strategy == "dive") {
                // Enter Twilight and return on a fixed schedule, without reading predators or food.
                target.y = tick < 1500 ? 1950.0F : start.y;
            } else if (strategy != "still") {
                throw std::invalid_argument("Unknown novice strategy");
            }
            run.step({target});
            lowest = std::min(lowest, run.population());
            if (run.game_over()) break;
        }
        std::cout << "strategy=" << strategy << " seed=" << seed << " tick=" << run.tick()
                  << " min_school=" << lowest << " survivors=" << run.population() << std::endl;
        if (run.game_over() || run.tick() != survival_ticks ||
            (strategy == "dive" && !run.progress().reached(Milestone::twilight))) {
            throw std::runtime_error("Novice school did not survive 60 seconds");
        }
    }
}

class Controller {
public:
    PlayerInput input(const Simulation& run) {
        const Vec2 center = run.school_center();
        const auto& world = run.world();
        if (!run.won() && run.level() == Simulation::max_level && run.population() >= 10 && run.satiety() > 35) {
            for (const auto& fish : world.agents) {
                if (fish.species == Species::leviathan) return {fish.position + fish.velocity * 0.17F};
            }
        }

        const Zone hunting_band = run.level() <= 3 ? Zone::sunlight : run.level() <= 5 ? Zone::twilight
                                                                                      : Zone::midnight;
        const auto& band = zone_parameters(hunting_band);
        const float size = run.body_size();
        const float hunger = run.satiety() < 40 ? 1.4F : 1.0F;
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
                if (!food.active() || (zone != hunting_band && hunger == 1.0F &&
                    run.level() < Simulation::max_level)) continue;
                consider(food.position, (run.level() <= 2 ? 1.1F : 0.55F) * hunger);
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
        const Vec2 destination = target_.value_or(Vec2{world.size.x * 0.5F,
                                                       world.size.y * (band.top + band.bottom) * 0.5F});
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

void play(std::uint32_t seed, Backend backend, std::size_t workers) {
    Simulation run(seed, {backend, 128, workers});
    std::optional<Simulation> reference;
    if (backend != Backend::brute) reference.emplace(seed);
    const auto compare = [&] {
        if (reference) require(run.same_state(*reference), "Backend disagrees with brute", run);
    };
    compare();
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
            require(run.choose_upgrade(upgrade), "Evolution rejected", run);
            if (reference) require(reference->choose_upgrade(upgrade), "Reference evolution rejected", run);
            compare();
        }
        const auto input = controller.input(run);
        const auto previous_tick = run.tick();
        run.step(input);
        require(run.tick() == previous_tick + 1, "Simulation must advance each tick", run);
        if (reference) reference->step(input);
        compare();
        require(!run.game_over(), "School went extinct", run);
        peak = std::max(peak, run.population());
        if (run.won() && victory == 0) {
            victory = run.tick();
            require(run.level() == Simulation::max_level, "Won before reaching maximum level", run);
            require(std::ranges::any_of(run.last_deaths(), [](const auto& death) {
                return death.species == Species::leviathan && death.cause == DeathCause::predation;
            }), "Victory needs a Leviathan kill", run);
        }
        if (victory && run.tick() >= victory + continuation) break;
        if (!victory && run.tick() >= deadline) break;
    }
    require(victory != 0 && victory <= deadline, "No victory", run);
    require(victory >= fastest_victory && victory <= slowest_victory, "Victory outside the 4–6 minute target", run);
    require(run.tick() == victory + continuation, "Post-victory simulation did not advance", run);
    for (const auto milestone : {Milestone::first_birth, Milestone::first_evolution, Milestone::twilight,
                                 Milestone::midnight, Milestone::first_swarm, Milestone::victory}) {
        require(run.progress().reached(milestone), milestone_name(milestone), run);
    }
    std::cout << "seed=" << seed << " backend=" << backend_names[static_cast<std::size_t>(backend)]
              << " victory_tick=" << victory << " continued_to=" << run.tick()
              << " peak_school=" << peak << " survivors=" << run.population() << '\n';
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
    if (argc == 3 && std::string_view(argv[1]) == "--novice") {
        novice(argv[2]);
        return 0;
    }
    if (argc > 4) throw std::invalid_argument("Usage: abyss_playthrough [seed [backend [workers]]]");
    const auto seed = argc > 1 ? number(argv[1]) : abyss::Simulation::default_seed;
    const auto backend = argc > 2 ? abyss::parse_backend(argv[2]) : abyss::Backend::brute;
    if (!backend) throw std::invalid_argument("Invalid backend");
    play(seed, *backend, argc > 3 ? number(argv[3]) : 0);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
