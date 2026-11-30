#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

namespace abyss {

void draw_frame(const Simulation& simulation, Camera2D camera, std::optional<Zone> notice, bool paused, bool demo);

}  // namespace abyss
