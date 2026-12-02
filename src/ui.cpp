#include "ui.hpp"

namespace abyss {

const Button* UiLayout::hovered(Vector2 mouse) const noexcept {
    for (std::size_t index = 0; index < count; ++index) {
        if (CheckCollisionPointRec(mouse, buttons[index].bounds)) return &buttons[index];
    }
    return nullptr;
}

UiLayout layout(Menu menu, const Simulation& simulation) {
    UiLayout result;
    const auto add = [&](Rectangle rect, UiAction action, const char* label, const char* detail = "") {
        result.buttons[result.count++] = {rect, action, label, detail};
    };
    switch (menu) {
    case Menu::title:
        add({104, 351, 272, 45}, UiAction::start, "Start game");
        add({104, 411, 164, 34}, UiAction::fullscreen,
            IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Windowed" : "Fullscreen");
        add({283, 411, 93, 34}, UiAction::quit, "Quit");
        break;
    case Menu::playing: add({24, 154, 108, 30}, UiAction::pause, "Pause"); break;
    case Menu::evolution: {
        constexpr std::array choices{UiAction::choice1, UiAction::choice2, UiAction::choice3};
        const auto offers = simulation.evolution_options();
        for (std::size_t index = 0; index < offers.size(); ++index) {
            const auto& info = upgrade_info(offers[index]);
            add({211, 226.0F + static_cast<float>(index) * 72.0F, 538, 61},
                 choices[index], info.name, info.description);
        }
        add({652, 441, 97, 25}, UiAction::quit, "Quit");
        break;
    }
    case Menu::paused:
    case Menu::victory:
        add({244, 328, 145, 38}, UiAction::resume, menu == Menu::victory ? "Continue" : "Resume");
        add({402, 328, 145, 38}, UiAction::restart, "Restart");
        add({560, 328, 145, 38}, UiAction::quit, "Quit");
        break;
    case Menu::restart:
        add({244, 328, 190, 38}, UiAction::confirm, "Restart run");
        add({450, 328, 145, 38}, UiAction::cancel, "Cancel");
        break;
    case Menu::extinct:
        add({244, 328, 145, 38}, UiAction::confirm, "Restart");
        add({402, 328, 145, 38}, UiAction::quit, "Quit");
        break;
    }
    return result;
}

bool over_hud(Vector2 mouse, bool developer_info) noexcept {
    return CheckCollisionPointRec(mouse, school_panel) || CheckCollisionPointRec(mouse, depth_panel) ||
           (developer_info && CheckCollisionPointRec(mouse, developer_panel)) ||
           CheckCollisionPointRec(mouse, {24, canvas_height - 48.0F,
                                           static_cast<float>(MeasureText(controls_text, 16) + 28), 29});
}

void draw_buttons(const UiLayout& layout, Vector2 mouse) {
    const auto* hovered = layout.hovered(mouse);
    for (std::size_t index = 0; index < layout.count; ++index) {
        const auto& button = layout.buttons[index];
        const bool highlighted = &button == hovered;
        const bool primary = button.action == UiAction::start;
        DrawRectangleRec(button.bounds, primary ? Color{151, 230, 203, 255} :
            highlighted ? Color{27, 66, 78, 255} : Color{15, 43, 58, 255});
        DrawRectangleLinesEx(button.bounds, 1,
                             highlighted ? Color{164, 247, 213, 255} : Color{62, 103, 116, 255});
        const int x = static_cast<int>(button.bounds.x);
        const int y = static_cast<int>(button.bounds.y);
        if (button.detail[0] != '\0') {
            DrawText(TextFormat("%d  %s", static_cast<int>(index + 1), button.title), x + 13, y + 9, 20,
                     Color{164, 247, 213, 255});
            DrawText(button.detail, x + 13, y + 35, 16, RAYWHITE);
        } else {
            const int width = MeasureText(button.title, 16);
            DrawText(button.title, x + (static_cast<int>(button.bounds.width) - width) / 2,
                     y + (static_cast<int>(button.bounds.height) - 16) / 2, 16,
                     primary ? Color{8, 39, 48, 255} : RAYWHITE);
        }
    }
}

}  // namespace abyss
