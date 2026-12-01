#include "abyss/simulation.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>

namespace {
using namespace abyss;
using Clock = std::chrono::steady_clock;

template<class T>
T number(std::string_view text, T low, T high) {
    T value{};
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || !(value >= low && value <= high)) {
        throw std::invalid_argument("Numeric argument out of range");
    }
    return value;
}

World normal_fixture(unsigned count, std::uint32_t seed) {
    World world = Simulation(seed).world();
    if (count < world.agents.size()) {
        // Thin each school proportionally; retain the leader and both predator species.
        const auto schools = static_cast<std::size_t>(
            std::ranges::count(world.agents, Species::schooling_fish, &Agent::species));
        const auto keep = count - (world.agents.size() - schools);
        std::size_t school = 0;
        std::erase_if(world.agents, [&](const Agent& agent) {
            if (agent.species != Species::schooling_fish) return false;
            const auto i = school++;
            return (i * keep / schools) == (school * keep / schools);
        });
    } else {
        const auto original = world.agents.size();
        while (world.agents.size() < count) {
            const auto i = world.agents.size() - original;
            Agent copy = world.agents[1 + i % (original - 1)];
            copy.id = world.agents.back().id + 1;
            const auto offset = static_cast<float>(i / (original - 1) + 1);
            copy.position.x = std::min(world.size.x, copy.position.x + 10.0F * offset);
            world.agents.push_back(copy);
        }
    }
    return world;
}

World fixture(std::string_view distribution, unsigned count, std::uint32_t seed) {
    if (distribution == "normal") return normal_fixture(count, seed);
    World world{{2400, 1800}, {}};
    std::mt19937 random(seed);
    const auto sample = [&] { return static_cast<float>(random() >> 8) * 0x1p-24F; };
    const auto point = [&]() -> Vec2 {
        const float x = sample();
        const float y = sample();
        if (distribution == "dense" || distribution == "carcasses") return {1160 + 45*x, 670 + 45*y};
        if (distribution == "clustered") {
            const float cx = sample() < 0.5F ? 620.0F : 1700.0F;
            const float cy = sample() < 0.5F ? 420.0F : 1150.0F;
            return {cx + 220*x, cy + 220*y};
        }
        return {20 + 2360*x, 20 + 1760*y};
    };
    for (unsigned i = 0; i < count; ++i) {
        const auto species = i == 0 ? Species::reef_swimmer : Species::schooling_fish;
        const auto& traits = species_parameters(species);
        Agent agent{i + 1, species, point(), {}, i == 0 ? 92.0F : 42.0F, traits.initial_size};
        agent.colony = i == 0 ? player_colony : schooling_colony;
        world.agents.push_back(agent);
    }
    for (int i = 0; i < 235; ++i) {
        // Keep plankton away from the carcass pile so it remains an active competitor.
        world.food.push_back({distribution == "carcasses" ? Vec2{20 + 2360*sample(), 20 + 450*sample()} : point()});
    }
    if (distribution == "carcasses") {
        for (unsigned i = 0; i < Simulation::carcass_limit; ++i) {
            world.carcasses.push_back({count + i + 1, hunter_colony, point(), 12, 120});
        }
    }
    return world;
}

void accumulate(TickProfile& sum, const TickProfile& tick) {
    for (std::size_t i = 0; i < sum.nanoseconds.size(); ++i) sum.nanoseconds[i] += tick.nanoseconds[i];
    sum.neighbor_candidates += tick.neighbor_candidates;
    sum.threat_candidates += tick.threat_candidates;
    sum.forage_candidates += tick.forage_candidates;
    sum.contact_candidates += tick.contact_candidates;
}

std::pair<std::size_t, std::size_t> occupancy(const World& world, float cell) {
    const auto columns = static_cast<std::size_t>(std::ceil(world.size.x / cell));
    const auto rows = static_cast<std::size_t>(std::ceil(world.size.y / cell));
    std::vector<std::size_t> counts(columns * rows);
    for (const auto& agent : world.agents) {
        const auto x = std::min(columns - 1, static_cast<std::size_t>(agent.position.x / cell));
        const auto y = std::min(rows - 1, static_cast<std::size_t>(agent.position.y / cell));
        ++counts[y * columns + x];
    }
    return {counts.size() - std::ranges::count(counts, 0), *std::ranges::max_element(counts)};
}
}

int main(int argc, char** argv) try {
    if (argc != 10 && argc != 11) {
        std::cerr << "Usage: abyss_benchmark BACKEND DISTRIBUTION AGENTS WORKERS CELL WARMUP TICKS TRIALS SEED [profile]\n";
        return 2;
    }
    const auto backend = std::string_view(argv[1]);
    const auto found = parse_backend(backend);
    if (!found) throw std::invalid_argument("Unknown backend");
    const std::string_view distribution = argv[2];
    if (distribution != "normal" && distribution != "uniform" && distribution != "clustered" &&
        distribution != "dense" && distribution != "carcasses") {
        throw std::invalid_argument("Unknown distribution");
    }
    const auto count = number<unsigned>(argv[3], 0, 10000);
    const auto workers = number<std::size_t>(argv[4], 0, 64);
    const auto cell = static_cast<float>(number<unsigned>(argv[5], 1, 4096));
    const auto warm = number<unsigned>(argv[6], 0, 100000);
    const auto ticks = number<unsigned>(argv[7], 1, 100000);
    const auto trials = number<unsigned>(argv[8], 1, 1000);
    const auto seed = number<std::uint32_t>(argv[9], 0, UINT32_MAX);
    const bool profile = argc == 11 && std::string_view(argv[10]) == "profile";
    if ((argc == 11 && !profile) || (distribution == "normal" ? count != 0 && count != 25 && count != 50 && count != 100
                                                             : count == 0)) {
        throw std::invalid_argument("normal requires AGENTS=0, 25, 50 or 100; other distributions require AGENTS>0");
    }
    const Execution execution{*found, cell, workers,
                              std::max<std::size_t>(count, Simulation::world_limit)};
    std::vector<PlayerInput> inputs;
    for (unsigned i = 0; i < warm + ticks; ++i) {
        // A predetermined controller in both modes; no backend-dependent steering input.
        inputs.push_back({Vec2{1050.0F + static_cast<float>((i * 7) % 270),
                               380.0F + static_cast<float>((i * 3) % 185)}, false, i % 97 < 10});
    }
    std::cout << "backend,distribution,requested_agents,initial_agents,final_agents,world_w,world_h,food_slots,"
                 "initial_carcasses,workers,cell_size,warmup_ticks,measured_ticks,trial,seed,mode,mean_ns,p95_ns,"
                 "ticks_per_second,digest,occupied_cells,initial_max_cell,final_max_cell,scavenges,"
                 "neighbor_candidates,threat_candidates,forage_candidates,contact_candidates";
    for (auto phase : phase_names) std::cout << ',' << phase << "_ns";
    std::cout << '\n' << std::setprecision(10);
    for (unsigned trial = 1; trial <= trials; ++trial) {
        Simulation simulation = count ? Simulation(fixture(distribution, count, seed), seed, execution)
                                      : Simulation(seed, execution);
        const auto initial = simulation.world().agents.size();
        const auto carcasses = simulation.world().carcasses.size();
        const auto [occupied, cell_max] = occupancy(simulation.world(), cell);
        std::size_t scavenges = 0;
        TickProfile total;
        std::vector<double> elapsed;
        elapsed.reserve(ticks);
        for (unsigned i = 0; i < warm + ticks; ++i) {
            while (!simulation.evolution_options().empty()) {
                if (!simulation.choose_upgrade(simulation.evolution_options().front())) {
                    throw std::runtime_error("Upgrade rejected");
                }
            }
            if (i < warm) {
                simulation.step(inputs[i]);
            } else {
                TickProfile detail;
                const auto start = Clock::now();
                simulation.step(inputs[i], profile ? &detail : nullptr);
                const auto finish = Clock::now();
                elapsed.push_back(std::chrono::duration<double, std::nano>(finish - start).count());
                scavenges += simulation.last_scavenges().size();
                if (profile) accumulate(total, detail);
            }
            if (simulation.tick() != i + 1) {
                throw std::runtime_error("Simulation stalled at tick " + std::to_string(i));
            }
            if (simulation.game_over()) {
                throw std::runtime_error("Colony went extinct at tick " + std::to_string(simulation.tick()));
            }
        }
        std::ranges::sort(elapsed);
        const double mean = std::accumulate(elapsed.begin(), elapsed.end(), 0.0) / ticks;
        const double p95 = elapsed[(95ULL*ticks + 99) / 100 - 1];
        const auto& world = simulation.world();
        std::cout << backend << ',' << distribution << ',' << count << ',' << initial << ',' << world.agents.size()
                  << ',' << world.size.x << ',' << world.size.y << ',' << world.food.size() << ',' << carcasses
                  << ',' << simulation.execution().workers << ',' << cell << ',' << warm << ',' << ticks << ',' << trial
                  << ',' << seed << ',' << (profile ? "profile" : "timing") << ',' << mean << ',' << p95 << ','
                  << 1'000'000'000.0 / mean << ',' << simulation.digest() << ',' << occupied << ',' << cell_max
                  << ',' << occupancy(world, cell).second << ',' << scavenges << ',' << total.neighbor_candidates << ','
                  << total.threat_candidates << ',' << total.forage_candidates << ',' << total.contact_candidates;
        for (auto value : total.nanoseconds) std::cout << ',' << value;
        std::cout << '\n';
    }
    return 0;
} catch (const std::exception& error) {
    std::cerr << "abyss_benchmark: " << error.what() << '\n';
    return 1;
}
