#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

#include <array>

namespace abyss {

inline constexpr int canvas_width = 960;
inline constexpr int canvas_height = 600;
inline constexpr Rectangle zone_notice_bounds{216, 469, 528, 62};
inline constexpr Rectangle leader_panel{24, 22, 254, 157};
inline constexpr Rectangle objective_panel{676, 72, 260, 113};
inline constexpr Rectangle developer_panel{660, 22, 276, 44};
inline constexpr const char* controls_text =
    "Mouse: swim  /  Click fish: hunt  /  Hold right: regroup  /  Space: burst";
enum class Menu { playing, paused, evolution, extinct, restart, title };
enum class UiAction { none, breed, pause, resume, restart, confirm, cancel, quit, choice1, choice2, choice3,
                      start, fullscreen, forage, attack, regroup };

struct Button {
    Rectangle bounds{};
    UiAction action = UiAction::none;
    const char* title = "";
    const char* detail = "";
    bool active = false;
};

struct UiLayout {
    std::array<Button, 5> buttons{};
    std::size_t count = 0;
    [[nodiscard]] const Button* hovered(Vector2 mouse) const noexcept;
};

[[nodiscard]] UiLayout layout(Menu menu, const Simulation& simulation, bool picking_prey, bool regroup);
[[nodiscard]] bool over_hud(Vector2 mouse, bool developer_info) noexcept;
[[nodiscard]] AgentId pick_fish(const World& world, Vector2 mouse, Camera2D camera) noexcept;
[[nodiscard]] AgentId pick_carcass(const World& world, Vec2 cursor) noexcept;
[[nodiscard]] bool over_plankton(const World& world, Vec2 cursor) noexcept;
void draw_buttons(const UiLayout& layout, Vector2 mouse);

}  // namespace abyss
