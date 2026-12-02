#pragma once

#include "abyss/simulation.hpp"
#include "ui.hpp"
#include "feedback.hpp"

#include <raylib.h>

namespace abyss {

struct ViewState {
    Menu menu = Menu::playing;
    bool hitboxes = false;
    bool developer_info = false;
    std::optional<double> last_tick_ms;
    Vector2 mouse{};
    std::span<const Feedback> feedback;
};

void draw_frame(const Simulation& simulation, Camera2D camera, const ViewState& state,
                RenderTexture2D canvas, Rectangle viewport);

}  // namespace abyss
