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
    bool demo = false;
    std::optional<AgentId> leviathan;
    int fps = 0;
    std::optional<double> last_tick_ms;
    double mean_tick_ms = 0;
    std::uint64_t timed_ticks = 0;
    Vector2 mouse{};
    std::span<const Feedback> feedback;
    float time = 0;
    float evolution_time = 0;
    float shake = 0;
    float loss_flash = 0;
    bool hold_picture = false;
    bool capture_impact = false;
    const char* audio_status = "";
};

inline constexpr float evolution_duration = 0.72F;

struct FrameLayout {
    int width;
    int height;
    Vector2 size;
    Vector2 menu_origin;

    [[nodiscard]] Vector2 mouse_position(Vector2 window_point, Vector2 window_size) const;
    [[nodiscard]] Camera2D world_camera(Camera2D camera) const;
};

[[nodiscard]] FrameLayout frame_layout(int width, int height);

class FrameRenderer {
public:
    FrameRenderer() = default;
    ~FrameRenderer();
    FrameRenderer(const FrameRenderer&) = delete;
    FrameRenderer& operator=(const FrameRenderer&) = delete;
    void draw(const UiFont& font, const Simulation& simulation, Camera2D camera,
              const ViewState& state, const FrameLayout& frame);

private:
    RenderTexture2D impact_{};
    bool impact_valid_ = false;
};

}  // namespace abyss
