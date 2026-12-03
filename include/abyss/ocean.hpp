#pragma once

namespace abyss {

enum class Zone { sunlight, twilight, midnight };

struct ZoneParameters {
    const char* name;
    const char* description;
    float top;
    float bottom;
    float food_breeding;
};

[[nodiscard]] const ZoneParameters& zone_parameters(Zone zone) noexcept;
[[nodiscard]] Zone zone_at(float depth_fraction) noexcept;

}  // namespace abyss
