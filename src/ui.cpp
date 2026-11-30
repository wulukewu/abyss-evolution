#include "ui.hpp"

#include <limits>

namespace abyss {

const Button* UiLayout::hovered(Vector2 mouse) const noexcept {
    for (std::size_t index = 0; index < count; ++index) {
        if (CheckCollisionPointRec(mouse, buttons[index].bounds)) {
            return &buttons[index];
        }
    }
    return nullptr;
}

UiLayout layout(Menu menu, const Simulation& simulation) {
    UiLayout result;
    if (menu == Menu::playing) {
        result.buttons[result.count++] = {{24, 223, 134, 30}, UiAction::breed,
            simulation.reproduction_enabled() ? "Breeding: on" : "Breeding: off"};
        result.buttons[result.count++] = {{167, 223, 108, 30}, UiAction::pause, "Pause"};
        return result;
    }
    if (menu == Menu::evolution) {
        constexpr std::array choices{UiAction::choice1, UiAction::choice2, UiAction::choice3};
        const auto offers = simulation.evolution_options();
        for (std::size_t index = 0; index < offers.size(); ++index) {
            const auto& info = upgrade_info(offers[index]);
            result.buttons[result.count++] = {{211, 226.0F + static_cast<float>(index) * 72.0F, 538, 61},
                choices[index], info.name, info.description};
        }
        result.buttons[result.count++] = {{652, 441, 97, 25}, UiAction::quit, "Quit"};
        return result;
    }
    if (menu == Menu::paused) {
        result.buttons[result.count++] = {{244, 328, 145, 38}, UiAction::resume, "Resume"};
        result.buttons[result.count++] = {{402, 328, 145, 38}, UiAction::restart, "Restart"};
        result.buttons[result.count++] = {{560, 328, 145, 38}, UiAction::quit, "Quit"};
    } else if (menu == Menu::restart) {
        result.buttons[result.count++] = {{244, 328, 190, 38}, UiAction::confirm, "Restart run"};
        result.buttons[result.count++] = {{450, 328, 145, 38}, UiAction::cancel, "Cancel"};
    } else {
        result.buttons[result.count++] = {{244, 328, 145, 38}, UiAction::confirm, "Restart"};
        result.buttons[result.count++] = {{402, 328, 145, 38}, UiAction::quit, "Quit"};
    }
    return result;
}

bool over_hud(Vector2 mouse) noexcept {
    return CheckCollisionPointRec(mouse, {20, 19, 291, 238}) ||
           CheckCollisionPointRec(mouse, {656, 19, 288, 282}) ||
           CheckCollisionPointRec(mouse, {20, 548, 916, 37});
}

AgentId pick_fish(const World& world, Vector2 mouse, Camera2D camera) noexcept {
    const Vector2 point = GetScreenToWorld2D(mouse, camera);
    const Vec2 cursor{point.x, point.y};
    const double tolerance = 4.0 / camera.zoom;
    AgentId picked = 0;
    double best = std::numeric_limits<double>::infinity();
    for (const Agent& agent : world.agents) {
        const auto body = fish_geometry(agent.pose());
        const double radius = body.body_radius + tolerance;
        const double distance = length_squared(cursor - agent.position);
        if (body_distance_squared(cursor, body) <= radius * radius &&
            (distance < best || (distance == best && agent.id < picked))) {
            best = distance;
            picked = agent.id;
        }
    }
    return picked;
}

void draw_buttons(const UiLayout& layout, Vector2 mouse) {
    const Button* hovered = layout.hovered(mouse);
    for (std::size_t index = 0; index < layout.count; ++index) {
        const Button& button = layout.buttons[index];
        const bool highlighted = &button == hovered;
        const bool down = highlighted && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        DrawRectangleRec(button.bounds, down ? Color{25, 88, 85, 255}
            : highlighted ? Color{27, 66, 78, 255} : Color{15, 43, 58, 255});
        DrawRectangleLinesEx(button.bounds, 1, highlighted ? Color{164, 247, 213, 255} : Color{62, 103, 116, 255});
        const int x = static_cast<int>(button.bounds.x);
        const int y = static_cast<int>(button.bounds.y);
        if (button.detail[0] != '\0') {
            DrawText(TextFormat("%d  %s", static_cast<int>(index + 1), button.title), x + 13, y + 9, 20,
                     Color{164, 247, 213, 255});
            DrawText(button.detail, x + 13, y + 35, 16, RAYWHITE);
        } else {
            const int width = MeasureText(button.title, 16);
            DrawText(button.title, x + (static_cast<int>(button.bounds.width) - width) / 2,
                     y + (static_cast<int>(button.bounds.height) - 16) / 2, 16, RAYWHITE);
        }
    }
}

}  // namespace abyss
