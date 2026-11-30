#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

namespace abyss {

void draw_frame(const World& world, const Agent& player, std::uint64_t tick, Camera2D camera);

}  // namespace abyss
