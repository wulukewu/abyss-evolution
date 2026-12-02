#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

namespace abyss {

inline constexpr int canvas_width = 960;
inline constexpr int canvas_height = 600;
inline constexpr Rectangle school_panel{24, 22, 254, 121};
inline constexpr Rectangle depth_panel{664, 78, 272, 42};
inline constexpr Rectangle developer_panel{660, 22, 276, 44};
inline constexpr const char* controls_text = "Mouse: swim  /  Space: sprint  /  Esc: pause";

enum class Menu { playing, paused, evolution, extinct, restart, title, victory };
enum class UiAction { none, pause, resume, restart, confirm, cancel, quit, choice1, choice2, choice3,
                      start, fullscreen };

struct Button {
    Rectangle bounds{};
    UiAction action = UiAction::none;
    const char* title = "";
    const char* detail = "";
};

struct UiLayout {
    std::array<Button, 4> buttons{};
    std::size_t count = 0;
    [[nodiscard]] const Button* hovered(Vector2 mouse) const noexcept;
};

[[nodiscard]] UiLayout layout(Menu menu, const Simulation& simulation);
[[nodiscard]] bool over_hud(Vector2 mouse, bool developer_info) noexcept;
void draw_buttons(const UiLayout& layout, Vector2 mouse);

}  // namespace abyss
