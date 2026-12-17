#include "abyss/simulation.hpp"
#include "abyss/basin.hpp"
#include "abyss/portable_math.hpp"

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

constexpr std::size_t predator_population(std::size_t base, Zone habitat) {
    return base * (4 + static_cast<unsigned>(habitat)) / 4;
}

constexpr std::array species_table{
    SpeciesParameters{"Your school", 14, 214, 610, 140, 0.10F, Zone::sunlight, Diet::peaceful, 0, 0},
    SpeciesParameters{"Sunlight shoal", 9, 102, 310, 108, 0.13F, Zone::sunlight, Diet::peaceful, 3250, 4000, Schooling::shoal},
    SpeciesParameters{"Shrimp", 4, 56, 265, 78, 0.13F, Zone::sunlight, Diet::peaceful, 790, 1000, Schooling::swarm},
    SpeciesParameters{"Puffer", 15, 62, 130, 100, 0.17F, Zone::sunlight, Diet::peaceful, 135, 170},
    SpeciesParameters{"Shallow hunter", 23, 135, 345, 165, 0.17F, Zone::sunlight, Diet::hunter, 85, 110},
    SpeciesParameters{"Lanternfish", 20, 110, 310, 122, 0.38F, Zone::twilight, Diet::peaceful, 340, 420, Schooling::shoal},
    SpeciesParameters{"Jellyfish", 30, 39, 90, 115, 0.43F, Zone::twilight, Diet::stinger,
                      predator_population(70, Zone::twilight), predator_population(90, Zone::twilight)},
    SpeciesParameters{"Squid", 34, 96, 420, 150, 0.42F, Zone::twilight, Diet::pouncer,
                      predator_population(55, Zone::twilight), predator_population(70, Zone::twilight)},
    SpeciesParameters{"Barracuda", 42, 149, 365, 182, 0.49F, Zone::twilight, Diet::hunter,
                      predator_population(54, Zone::twilight), predator_population(70, Zone::twilight)},
    SpeciesParameters{"Angler", 49, 129, 440, 178, 0.69F, Zone::midnight, Diet::ambusher,
                      predator_population(31, Zone::midnight), predator_population(40, Zone::midnight)},
    SpeciesParameters{"Gulper eel", 61, 141, 350, 190, 0.83F, Zone::midnight, Diet::hunter,
                      predator_population(31, Zone::midnight), predator_population(40, Zone::midnight)},
    SpeciesParameters{"Deep octopus", 65, 148, 460, 200, 0.87F, Zone::midnight, Diet::ambusher,
                      predator_population(26, Zone::midnight), predator_population(35, Zone::midnight)},
    SpeciesParameters{"Leviathan", 110, 91, 250, 240, 0.955F, Zone::midnight, Diet::hunter, 0, 1},
};
static_assert(species_table.size() == static_cast<std::size_t>(Species::count));
constexpr std::array replenishable{Species::shoal, Species::shrimp, Species::puffer, Species::shallow_hunter,
    Species::lanternfish, Species::jellyfish, Species::squid, Species::barracuda, Species::angler,
    Species::gulper, Species::octopus};
constexpr std::array bands{Zone::sunlight, Zone::twilight, Zone::midnight};
constexpr Vec2 ocean_size{20000, 16000};
constexpr Vec2 nursery{1170, 440};
constexpr float tau = 6.28318530718F;
constexpr unsigned sites_per_zone = 4;

// All callers use finite, nonnegative endpoints and a weight in [0, 1).
float interpolate(float start, float end, float weight) noexcept {
    return start + weight * (end - start);
}

bool near_nursery(const World& world, Species species, Vec2 position, float clearance) {
    const auto& parameters = species_parameters(species);
    return world.nursery && parameters.diet != Diet::peaceful &&
        parameters.size > species_parameters(Species::player).size &&
        length_squared(position - *world.nursery) < static_cast<double>(clearance) * clearance;
}

/// Open-water share of each depth band in thousandths (1000 without a basin), measured once for
/// the fixed normal-play basin; counts scale by it so density matches the rectangular ocean.
std::size_t band_permille(const World& world, Zone zone) {
    if (!world.basin) return 1000;
    static const std::array<std::size_t, 3> permille = [&world] {
        std::array<std::size_t, 3> out{};
        for (std::size_t i = 0; i < out.size(); ++i) {
            const auto& band = zones[i];
            out[i] = static_cast<std::size_t>(basin_open_fraction(world, band.top, band.bottom) * 1000.0F + .5F);
            // Bands that are nearly all open water (the sunlit band, ~97%) keep the rectangle's
            // counts so the accepted opening ecology, and the draws that follow it, stay unchanged.
            if (out[i] >= 950) out[i] = 1000;
        }
        return out;
    }();
    return permille[static_cast<std::size_t>(zone)];
}

/// A band population or food count scaled to the open water of its band (at least one).
std::size_t band_count(const World& world, Zone zone, std::size_t count) {
    if (count == 0) return 0;
    return std::max<std::size_t>(1, count * band_permille(world, zone) / 1000);
}

/// Whether the ordinal-th of a band's rectangle-sized items is kept after thinning to its open
/// water. Callers still draw every item, so the random stream (and the sunlit opening that later
/// draws from it) matches the rectangular ocean; band_count() items are kept in total.
bool band_keeps(const World& world, Zone zone, std::size_t ordinal) {
    const auto permille = band_permille(world, zone);
    return (ordinal + 1) * permille / 1000 > ordinal * permille / 1000;
}

float sample(std::mt19937& random) {
    // Use the upper 24 bits, exactly representable in a float on supported toolchains.
    return static_cast<float>(random() >> 8) * 0x1p-24F;
}

std::vector<Hotspot> make_hotspots(const World& world, unsigned seed) {
    // Independent from the ecology draws, so layout generation cannot change their order.
    std::mt19937 layout(seed ^ 0xba7e501u);
    std::vector<Hotspot> sites;
    sites.reserve(bands.size() * sites_per_zone);
    for (const auto zone : bands) {
        const auto& band = zones[static_cast<std::size_t>(zone)];
        for (unsigned i = 0; i < sites_per_zone; ++i) {
            const float across = i * .25F + .075F + .09F * sample(layout);
            // In the basin the deep sites sit above the canyon mouth (76% depth), wholly in midnight water.
            const bool upper_midnight = world.basin && zone == Zone::midnight;
            const float y = ocean_size.y * (upper_midnight ? interpolate(.648F, .692F, sample(layout))
                                                           : interpolate(band.top, band.bottom, .24F + .52F * sample(layout)));
            const float radius = 540.0F + 140.0F * sample(layout);
            // Spread the sites across the open water at their depth; walls narrow downward, so the
            // tighter span (at the bottom of the disc) bounds the placement.
            const auto top = basin_span(world, y - radius);
            const auto bottom = basin_span(world, y + radius);
            const float left = std::max(top.left, bottom.left) + radius;
            const float right = std::min(top.right, bottom.right) - radius;
            // Keep the rectangle's layout where it already fits between the walls; otherwise
            // spread the site across the open water at its depth.
            const float original = ocean_size.x * across;
            const float x = original >= left && original <= right ? original
                                                                  : left + (right - left) * ((across - .075F) / .84F);
            // One reef follows the opening eastward route without moving the nursery.
            const bool first_reef = zone == Zone::sunlight && i == 0;
            sites.push_back({first_reef ? Vec2{2200.0F + (x - 2400.0F) * .10F, 1020.0F + (y - 2000.0F) * .07F}
                                        : Vec2{x, y}, radius, zone});
        }
    }
    return sites;
}

Vec2 scatter(const Hotspot& spot, float radius_fraction, std::mt19937& generator) {
    const float angle = tau * sample(generator);
    const float radius = spot.radius * radius_fraction * std::sqrt(sample(generator));
    const auto heading = portable_math::sin_cos(angle);
    return spot.center + Vec2{static_cast<float>(heading.cos), static_cast<float>(heading.sin)} * radius;
}

bool on_nursery_shelf(Vec2 point) {
    return point.x < nursery.x + 590.0F && point.y < ocean_size.y * .30F;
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
                       {}, true, 0.0F, nursery}, seed, execution) {
    world_.basin = true;
    world_.hotspots = make_hotspots(world_, seed);
    std::mt19937 site_random(seed ^ 0x0cea4u);
    std::mt19937 food_random(seed ^ 0xf00dc3u);
    for (auto species : replenishable) {
        const auto& parameters = species_parameters(species);
        const std::size_t group = parameters.schooling == Schooling::swarm ? 10 :
                                  parameters.schooling == Schooling::shoal ? 6 : 1;
        for (std::size_t i = 0; i < parameters.maximum; i += group) {
            auto hotspot = spawn_hotspot(species, i / group);
            Vec2 center = sample_spawn(species, std::nullopt);
            while (near_nursery(world_, species, center, nursery_radius + 40.0F)) {
                center = sample_spawn(species, std::nullopt);
            }
            // The nursery shelf keeps an ambient ecosystem and a lower-density descent route.
            if (on_nursery_shelf(center)) hotspot.reset();
            if (hotspot) {
                const auto& site = world_.hotspots[*hotspot];
                center = scatter(site, .88F, site_random);
                while (near_nursery(world_, species, center, nursery_radius + 40.0F)) {
                    center = scatter(site, .88F, site_random);
                }
            }
            const float direction = sample(random_) * tau;
            for (std::size_t member = 0; member < group && i + member < parameters.maximum; ++member) {
                const Vec2 offset{(sample(random_) - 0.5F) * 52.0F, (sample(random_) - 0.5F) * 44.0F};
                if (band_keeps(world_, parameters.habitat, i + member)) add_wild(species, center + offset, direction, hotspot);
            }
        }
    }
    const auto& boss = species_parameters(Species::leviathan);
    add_wild(Species::leviathan, basin_lair(world_, boss.preferred_depth), 0);
    leviathan_lairs_[0] = world_.agents.back().id;
    world_.food = {{{1230, 440}}, {{1290, 440}}, {{1340, 440}}};
    // Cumulative plankton totals per band for the rectangular ocean. Every item is still drawn;
    // each band keeps the share that fits its open water.
    constexpr std::array food_totals{1600u, 2350u, 2800u};
    std::size_t drawn = world_.food.size();
    for (std::size_t i = 0; i < bands.size(); ++i) {
        std::size_t offset = 0;
        for (; drawn < food_totals[i]; ++drawn, ++offset) {
            const auto ambient = sample_in(bands[i]);
            const bool keep = band_keeps(world_, bands[i], offset);
            if (offset % 2 == 0 && !on_nursery_shelf(ambient)) {
                const auto site = i * sites_per_zone + (offset / 2) % sites_per_zone;
                const auto point = scatter(world_.hotspots[site], 1, food_random);
                if (keep) world_.food.push_back({point, 0, site});
            } else if (keep) {
                world_.food.push_back({ambient});
            }
        }
    }
    if (world_.agents.size() > execution_.population_limit) throw std::invalid_argument("Normal world exceeds limit");
}

Vec2 Simulation::sample_in(Zone zone) {
    const auto& band = zone_parameters(zone);
    const float across = interpolate(0.02F, 0.98F, sample(random_));
    const float y = world_.size.y * interpolate(band.top, band.bottom, interpolate(0.03F, 0.97F, sample(random_)));
    const Vec2 original{world_.size.x * across, y};
    if (!world_.basin || inside_basin(world_, original, 60.0F)) return original;
    // Same draws as the rectangle; a point inside the rock is spread across the open water at that
    // depth instead (and kept above the floor).
    const auto span = basin_span(world_, y);
    return confine_to_basin(world_, {span.left + (span.right - span.left) * across, y}, 60.0F);
}

Vec2 Simulation::sample_hotspot(std::size_t index, float radius_fraction) {
    return scatter(world_.hotspots[index], radius_fraction, random_);
}

std::optional<std::size_t> Simulation::spawn_hotspot(Species species, std::size_t ordinal) const noexcept {
    const auto& parameters = species_parameters(species);
    const unsigned stride = parameters.diet == Diet::peaceful ? 4 : 3;
    if (ordinal % stride != 1) return std::nullopt;
    const auto zone = parameters.habitat;
    const auto count = static_cast<std::size_t>(std::ranges::count(world_.hotspots, zone, &Hotspot::zone));
    if (count == 0) return std::nullopt;
    auto remaining = (ordinal / stride) % count;
    for (std::size_t i = 0; i < world_.hotspots.size(); ++i) {
        if (world_.hotspots[i].zone != zone) continue;
        if (remaining == 0) return i;
        --remaining;
    }
    return std::nullopt;
}

Vec2 Simulation::sample_spawn(Species species, std::optional<std::size_t> hotspot) {
    if (hotspot) return sample_hotspot(*hotspot, .88F);
    const auto& parameters = species_parameters(species);
    Vec2 position = sample_in(parameters.habitat);
    position.y = interpolate(position.y, world_.size.y * parameters.preferred_depth, 0.25F);
    return position;
}

void Simulation::add_wild(Species species, Vec2 position, float direction, std::optional<std::size_t> hotspot) {
    const auto& parameters = species_parameters(species);
    const auto& band = zone_parameters(parameters.habitat);
    position.x = std::clamp(position.x, 0.0F, world_.size.x);
    position.y = std::clamp(position.y, world_.size.y * band.top, world_.size.y * (band.bottom - 0.001F));
    if (world_.basin) position = confine_to_basin(world_, position, parameters.size);
    const auto rotation = portable_math::sin_cos(direction);
    const Vec2 heading{static_cast<float>(rotation.cos), static_cast<float>(rotation.sin)};
    world_.agents.push_back({static_cast<AgentId>(next_id_++), species, position,
        heading * (parameters.speed * 0.45F), parameters.size, heading,
        wild_health_capacity(species, parameters.size), 0, world_.depth_at(position)});
    world_.agents.back().hotspot = hotspot;
}

Vec2 Simulation::leviathan_home(AgentId id) const noexcept {
    const auto& parameters = species_parameters(Species::leviathan);
    const Vec2 lair = basin_lair(world_, parameters.preferred_depth);
    const auto held = std::ranges::find(leviathan_lairs_, id);
    const auto lane = held == leviathan_lairs_.end() ? 0 : held - leviathan_lairs_.begin();
    if (lane == 0) return lair;
    // Lairs 1, 2, ... alternate left and right of the original, one more spacing out each pair.
    const float side = lane % 2 == 1 ? -1.0F : 1.0F;
    const float offset = side * leviathan_lair_spacing * static_cast<float>((lane + 1) / 2);
    const auto span = basin_span(world_, lair.y);
    const float low = span.left + parameters.size, high = span.right - parameters.size;
    return {low < high ? std::clamp(lair.x + offset, low, high) : lair.x, lair.y};
}

void Simulation::return_leviathans() {
    for (auto& id : leviathan_lairs_) {
        if (id != 0 && !find_agent(id)) id = 0;
    }
    if (std::ranges::find(leviathan_lairs_, AgentId{0}) == leviathan_lairs_.end()) {
        leviathan_return_ = 0;
        return;
    }
    if (leviathan_return_ < leviathan_return_ticks) {
        ++leviathan_return_;
        return;
    }
    if (world_.agents.size() >= execution_.population_limit || next_id_ > std::numeric_limits<AgentId>::max()) return;
    // A Leviathan never rises on top of the school: lairs it is near wait until it swims off.
    constexpr double clearance_squared = static_cast<double>(leviathan_rise_clearance) * leviathan_rise_clearance;
    for (std::size_t lane = 0; lane < leviathan_lairs_.size(); ++lane) {
        if (leviathan_lairs_[lane] != 0) continue;
        const auto id = static_cast<AgentId>(next_id_);
        leviathan_lairs_[lane] = id;
        const Vec2 home = leviathan_home(id);
        if (std::ranges::any_of(world_.agents, [&](const Agent& fish) {
                return fish.player() && length_squared(fish.position - home) < clearance_squared;
            })) {
            leviathan_lairs_[lane] = 0;
            continue;
        }
        add_wild(Species::leviathan, home, 0);
        leviathan_return_ = 0;
        return;
    }
}

void Simulation::replenish_population() {
    if (game_over()) return;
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
        const bool mature_hunters = world_.nursery && tick_ >= nursery_refuge_ticks &&
            parameters.diet != Diet::peaceful && parameters.diet != Diet::stinger;
        const auto capacity = band_count(world_, parameters.habitat, parameters.maximum);
        const auto maximum = mature_hunters ? capacity * 13 / 10 : capacity;
        // Raising the deep refill threshold as far as the shallow one overshot
        // the target population increase in the deeper bands.
        const auto minimum_factor = parameters.habitat == Zone::sunlight ? 12u : 10u;
        const auto minimum = mature_hunters ? maximum * minimum_factor / 13
                                            : band_count(world_, parameters.habitat, parameters.minimum);
        if (count >= minimum) continue;
        const auto limit = std::min(maximum, count + std::max<std::size_t>(4, maximum / 12));
        while (count < limit && world_.agents.size() < execution_.population_limit &&
               next_id_ <= std::numeric_limits<AgentId>::max()) {
            bool placed = false;
            auto preferred = spawn_hotspot(species, static_cast<std::size_t>(next_id_));
            if (mature_hunters && species == Species::shallow_hunter && next_id_ % 2 == 0 &&
                !world_.hotspots.empty() && world_.hotspots.front().zone == Zone::sunlight) {
                preferred = 0;
            }
            for (unsigned attempt = 0; attempt < 8; ++attempt) {
                // Allow ambient fallback if the school blocks the preferred site.
                const auto hotspot = attempt < 4 ? preferred : std::nullopt;
                const Vec2 point = sample_spawn(species, hotspot);
                if (near_nursery(world_, species, point, nursery_radius + 40.0F)) continue;
                if (std::ranges::any_of(std::span(school).first(players), [&](Vec2 fish) {
                        return length_squared(point - fish) < clearance_squared;
                    })) continue;
                add_wild(species, point, sample(random_) * tau, hotspot);
                if (mature_hunters && species == Species::shallow_hunter && count >= capacity &&
                    (count - capacity) % 2 == 0) {
                    // Larger hunters arrive with the late surplus; the starting cohort stays recognizable.
                    constexpr float adult_scale = 1.35F;
                    auto& newcomer = world_.agents.back();
                    newcomer.body_size *= adult_scale;
                    *newcomer.wild_health *= adult_scale;
                }
                ++count;
                placed = true;
                break;
            }
            if (!placed) break;
        }
    }
}

}  // namespace abyss
