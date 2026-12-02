#include "abyss/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace abyss {
namespace {

constexpr float twilight_start = 0.25F;
constexpr float midnight_start = 0.60F;
constexpr std::array zones{
    ZoneParameters{"Sunlight Zone", "Feed and grow your school.", 0.0F, twilight_start, 13.0F},
    ZoneParameters{"Twilight Zone", "Larger prey live deeper.", twilight_start, midnight_start, 18.0F},
    ZoneParameters{"Midnight Zone", "Find the Leviathan near the seafloor.", midnight_start, 1.0F, 24.0F},
};

constexpr std::array species_table{
    SpeciesParameters{"Your school", 14, 214, 610, 140, 0.10F, Zone::sunlight, Diet::peaceful, 0, 0},
    SpeciesParameters{"Sunlight shoal", 9, 102, 310, 108, 0.13F, Zone::sunlight, Diet::peaceful, 3250, 4000, Schooling::shoal},
    SpeciesParameters{"Shrimp", 4, 56, 265, 78, 0.13F, Zone::sunlight, Diet::peaceful, 790, 1000, Schooling::swarm},
    SpeciesParameters{"Puffer", 15, 62, 130, 100, 0.17F, Zone::sunlight, Diet::peaceful, 135, 170},
    SpeciesParameters{"Shallow hunter", 23, 135, 345, 165, 0.17F, Zone::sunlight, Diet::hunter, 85, 110},
    SpeciesParameters{"Lanternfish", 20, 110, 310, 122, 0.38F, Zone::twilight, Diet::peaceful, 340, 420, Schooling::shoal},
    SpeciesParameters{"Jellyfish", 30, 39, 90, 115, 0.43F, Zone::twilight, Diet::stinger, 70, 90},
    SpeciesParameters{"Squid", 34, 96, 420, 150, 0.42F, Zone::twilight, Diet::pouncer, 55, 70},
    SpeciesParameters{"Barracuda", 42, 149, 365, 182, 0.49F, Zone::twilight, Diet::hunter, 54, 70},
    SpeciesParameters{"Angler", 49, 129, 440, 178, 0.69F, Zone::midnight, Diet::ambusher, 31, 40},
    SpeciesParameters{"Gulper eel", 61, 141, 350, 190, 0.83F, Zone::midnight, Diet::hunter, 31, 40},
    SpeciesParameters{"Deep octopus", 65, 148, 460, 200, 0.87F, Zone::midnight, Diet::ambusher, 26, 35},
    SpeciesParameters{"Leviathan", 110, 91, 250, 240, 0.955F, Zone::midnight, Diet::hunter, 0, 1},
};
static_assert(species_table.size() == static_cast<std::size_t>(Species::count));
constexpr std::array replenishable{Species::shoal, Species::shrimp, Species::puffer, Species::shallow_hunter,
    Species::lanternfish, Species::jellyfish, Species::squid, Species::barracuda, Species::angler,
    Species::gulper, Species::octopus};
constexpr std::array bands{Zone::sunlight, Zone::twilight, Zone::midnight};
constexpr Vec2 ocean_size{20000, 16000};
constexpr Vec2 nursery{1170, 440};

bool near_nursery(const World& world, Species species, Vec2 position, float clearance) {
    const auto& parameters = species_parameters(species);
    return world.nursery && parameters.diet != Diet::peaceful &&
        parameters.size > species_parameters(Species::player).size &&
        length_squared(position - *world.nursery) < static_cast<double>(clearance) * clearance;
}

float sample(std::mt19937& random) {
    // Use the upper 24 bits, exactly representable in a float on supported toolchains.
    return static_cast<float>(random() >> 8) * 0x1p-24F;
}

}  // namespace

const ZoneParameters& zone_parameters(Zone zone) noexcept {
    return zones[static_cast<std::size_t>(zone)];
}

Zone zone_at(float depth_fraction) noexcept {
    if (depth_fraction < twilight_start) return Zone::sunlight;
    return depth_fraction < midnight_start ? Zone::twilight : Zone::midnight;
}

const SpeciesParameters& species_parameters(Species species) noexcept {
    return species_table[static_cast<std::size_t>(species)];
}

Simulation::Simulation(std::uint32_t seed, Execution execution)
    : Simulation(World{ocean_size, {{1, Species::player, {1190, 440}},
                                   {2, Species::player, {1160, 461}},
                                   {3, Species::player, {1160, 419}}},
                       {}, true, 74.0F, nursery}, seed, execution) {
    constexpr float tau = 6.28318530718F;
    for (auto species : replenishable) {
        const auto& parameters = species_parameters(species);
        const std::size_t group = parameters.schooling == Schooling::swarm ? 10 :
                                  parameters.schooling == Schooling::shoal ? 6 : 1;
        for (std::size_t i = 0; i < parameters.maximum; i += group) {
            Vec2 center = sample_spawn(species);
            while (near_nursery(world_, species, center, nursery_radius + 40.0F)) {
                center = sample_spawn(species);
            }
            const float direction = sample(random_) * tau;
            for (std::size_t member = 0; member < group && i + member < parameters.maximum; ++member) {
                const Vec2 offset{(sample(random_) - 0.5F) * 52.0F, (sample(random_) - 0.5F) * 44.0F};
                add_wild(species, center + offset, direction);
            }
        }
    }
    const auto& boss = species_parameters(Species::leviathan);
    add_wild(Species::leviathan, {ocean_size.x * 0.5F, ocean_size.y * boss.preferred_depth}, 0);
    world_.food = {{{1230, 440}}, {{1290, 440}}, {{1340, 440}}};
    constexpr std::array food_totals{1600u, 2350u, 2800u};
    for (std::size_t i = 0; i < bands.size(); ++i) {
        while (world_.food.size() < food_totals[i]) world_.food.push_back({sample_in(bands[i])});
    }
    if (world_.agents.size() > execution_.population_limit) throw std::invalid_argument("Normal world exceeds limit");
}

Vec2 Simulation::sample_in(Zone zone) {
    const auto& band = zone_parameters(zone);
    return {world_.size.x * std::lerp(0.02F, 0.98F, sample(random_)),
            world_.size.y * std::lerp(band.top, band.bottom, std::lerp(0.03F, 0.97F, sample(random_)))};
}

Vec2 Simulation::sample_spawn(Species species) {
    const auto& parameters = species_parameters(species);
    Vec2 position = sample_in(parameters.habitat);
    position.y = std::lerp(position.y, world_.size.y * parameters.preferred_depth, 0.25F);
    return position;
}

void Simulation::add_wild(Species species, Vec2 position, float direction) {
    const auto& parameters = species_parameters(species);
    const auto& band = zone_parameters(parameters.habitat);
    position.x = std::clamp(position.x, 0.0F, world_.size.x);
    position.y = std::clamp(position.y, world_.size.y * band.top, world_.size.y * (band.bottom - 0.001F));
    const Vec2 heading{std::cos(direction), std::sin(direction)};
    world_.agents.push_back({static_cast<AgentId>(next_id_++), species, position,
        heading * (parameters.speed * 0.45F), parameters.size, heading,
        species == Species::leviathan ? 420.0F : 0.85F * parameters.size, 0, world_.depth_at(position)});
}

void Simulation::replenish_population() {
    if (game_over()) return;
    constexpr float tau = 6.28318530718F;
    constexpr double clearance_squared = 275.0 * 275.0;
    std::array<std::size_t, species_table.size()> counts{};
    std::array<Vec2, player_limit> school{};
    std::size_t players = 0;
    for (const auto& fish : world_.agents) {
        ++counts[static_cast<std::size_t>(fish.species)];
        if (fish.player()) school[players++] = fish.position;
    }
    for (auto species : replenishable) {
        const auto& parameters = species_parameters(species);
        auto& count = counts[static_cast<std::size_t>(species)];
        if (count >= parameters.minimum) continue;
        const auto limit = std::min(parameters.maximum, count + std::max<std::size_t>(4, parameters.maximum / 12));
        while (count < limit && world_.agents.size() < execution_.population_limit &&
               next_id_ <= std::numeric_limits<AgentId>::max()) {
            bool placed = false;
            for (unsigned attempt = 0; attempt < 8; ++attempt) {
                const Vec2 point = sample_spawn(species);
                if (tick_ <= nursery_ticks && near_nursery(world_, species, point, nursery_radius + 40.0F)) continue;
                if (std::ranges::any_of(std::span(school).first(players), [&](Vec2 fish) {
                        return length_squared(point - fish) < clearance_squared;
                    })) continue;
                add_wild(species, point, sample(random_) * tau);
                ++count;
                placed = true;
                break;
            }
            if (!placed) break;
        }
    }
}

}  // namespace abyss
