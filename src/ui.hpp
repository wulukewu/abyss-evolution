#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

#include <array>

namespace abyss {

enum class Menu { playing, paused, evolution, extinct, restart };
enum class UiAction { none, breed, pause, resume, restart, confirm, cancel, quit, choice1, choice2, choice3 };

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
[[nodiscard]] bool over_hud(Vector2 mouse) noexcept;
[[nodiscard]] AgentId pick_fish(const World& world, Vector2 mouse, Camera2D camera) noexcept;
void draw_buttons(const UiLayout& layout, Vector2 mouse);

}  // namespace abyss
