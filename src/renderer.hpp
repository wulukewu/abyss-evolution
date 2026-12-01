#pragma once

#include "abyss/simulation.hpp"
#include "ui.hpp"

#include <raylib.h>

namespace abyss {

struct ViewState {
    Menu menu = Menu::playing;
    std::optional<Zone> notice;
    AgentId hover = 0;
    const char* message = nullptr;
    bool demo = false;
    bool hitboxes = false;
    bool developer_info = false;
    std::optional<double> last_tick_ms;
    std::optional<Vec2> destination;
};

void draw_frame(const Simulation& simulation, Camera2D camera, const ViewState& state);

}  // namespace abyss
