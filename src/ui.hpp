#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

#include <array>
#include <optional>
#include <string_view>

namespace abyss {

inline constexpr int canvas_width = 960;
inline constexpr int canvas_height = 600;
inline constexpr Rectangle zone_notice_bounds{216, 469, 528, 62};
inline constexpr Rectangle leader_panel{24, 22, 254, 157};
inline constexpr Rectangle objective_panel{676, 72, 260, 113};
inline constexpr Rectangle developer_panel{660, 22, 276, 44};
inline constexpr const char* controls_text =
    "Mouse: swim  /  Click fish: hunt  /  Hold right: regroup  /  Space: burst";
enum class Menu { playing, paused, evolution, extinct, restart, title, demo_picker };
enum class UiAction { none, breed, pause, resume, restart, confirm, cancel, quit, choice1, choice2, choice3,
                      start, fullscreen, forage, attack, regroup, demo_menu, demo_load };

enum class Demo { none, colony, evolution, combat, midnight, danger, extinction, school };
struct DemoScenario {
    Demo scene;
    std::string_view name;
    const char* title;
    const char* detail;
};
inline constexpr std::array demo_scenarios{
    DemoScenario{Demo::none, "normal", "Normal start", "One fish, original ocean"},
    DemoScenario{Demo::colony, "colony", "Grown colony", "Four fish, plankton trail"},
    DemoScenario{Demo::evolution, "evolution", "Evolution", "Feed and choose an upgrade"},
    DemoScenario{Demo::combat, "combat", "Cooperative hunt", "Order a hunt and share food"},
    DemoScenario{Demo::midnight, "midnight", "Deep survival", "Adapt and hold for 12 seconds"},
    DemoScenario{Demo::danger, "danger", "Leader succession", "Watch a hunter and the handoff"},
    DemoScenario{Demo::extinction, "extinction", "Extinction", "Recover from the Game Over screen"},
    DemoScenario{Demo::school, "school", "Schooling fish", "Compare contact and biting"},
};
inline constexpr Rectangle demo_panel{169, 73, 622, 457};
inline constexpr Rectangle demo_badge{346, 22, 268, 31};

struct Button {
    Rectangle bounds{};
    UiAction action = UiAction::none;
    const char* title = "";
    const char* detail = "";
    bool active = false;
    std::optional<Demo> scene;
};

struct UiLayout {
    std::array<Button, demo_scenarios.size() + 1> buttons{};
    std::size_t count = 0;
    [[nodiscard]] const Button* hovered(Vector2 mouse) const noexcept;
};

[[nodiscard]] UiLayout layout(Menu menu, const Simulation& simulation, bool picking_prey, bool regroup);
[[nodiscard]] bool over_hud(Vector2 mouse, bool developer_info, bool demo_mode = false) noexcept;
[[nodiscard]] AgentId pick_fish(const World& world, Vector2 mouse, Camera2D camera) noexcept;
[[nodiscard]] AgentId pick_carcass(const World& world, Vec2 cursor) noexcept;
[[nodiscard]] bool over_plankton(const World& world, Vec2 cursor) noexcept;
void draw_buttons(const UiLayout& layout, Vector2 mouse);

}  // namespace abyss
