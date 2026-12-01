#include "abyss/ocean.hpp"

#include <array>
#include <cstddef>

namespace abyss {
namespace {

constexpr float twilight_start = 0.38F;
constexpr float midnight_start = 0.70F;
constexpr std::array zones{
    ZoneParameters{"Sunlight Zone", "Feed your colony. Slow down here to heal faster.",
                   0.0F, twilight_start, 18.0F},
    ZoneParameters{"Twilight Zone", "Follow richer food; avoid or hunt the predators.",
                   twilight_start, midnight_start, 25.0F},
    ZoneParameters{"Midnight Zone", "Share rich food and keep three fish well fed.",
                   midnight_start, 1.0F, 38.0F},
};

}  // namespace

const ZoneParameters& zone_parameters(Zone zone) noexcept {
    return zones[static_cast<std::size_t>(zone)];
}

Zone zone_at(float depth_fraction) noexcept {
    if (depth_fraction < twilight_start) {
        return Zone::sunlight;
    }
    return depth_fraction < midnight_start ? Zone::twilight : Zone::midnight;
}

}  // namespace abyss
