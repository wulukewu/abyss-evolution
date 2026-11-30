#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

namespace abyss {

void draw_frame(const World& world, const Agent* leader, std::uint64_t tick, Camera2D camera,
                std::optional<Zone> notice);

}  // namespace abyss
