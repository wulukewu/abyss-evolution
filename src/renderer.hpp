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
    int fps = 0;
    std::optional<double> last_tick_ms;
    Vector2 mouse{};
    std::span<const Feedback> feedback;
    float time = 0;
    float evolution_time = 0;
    float shake = 0;
    float loss_flash = 0;
    bool hold_picture = false;
    const char* audio_status = "";
};

inline constexpr float evolution_duration = 0.72F;

void draw_frame(const UiFont& font, const Simulation& simulation, Camera2D camera, const ViewState& state,
                RenderTexture2D canvas, Rectangle viewport);

}  // namespace abyss
