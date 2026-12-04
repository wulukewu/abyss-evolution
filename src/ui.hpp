#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

namespace abyss {

inline constexpr int canvas_width = 960;
inline constexpr int canvas_height = 600;
inline constexpr Color interface_ink{7, 15, 31, 255};
inline constexpr Color interface_panel{11, 24, 42, 245};
inline constexpr Color interface_text{232, 246, 248, 255};
inline constexpr Color interface_muted{159, 187, 203, 255};
inline constexpr Color interface_violet{186, 163, 255, 255};

enum class Menu { playing, paused, evolving, evolution, extinct, restart, title, victory, guide, credits, atlas, demo };
enum class UiAction { none, pause, resume, restart, confirm, cancel, quit, choice1, choice2, choice3,
                      start, fullscreen, guide, credits, atlas, back,
                      demo_opening, demo_twilight, demo_evolution, demo_leviathan, demo_extinction };

class UiFont {
public:
    UiFont();
    ~UiFont();
    UiFont(const UiFont&) = delete;
    UiFont& operator=(const UiFont&) = delete;
    void text(const char* value, float x, float y, float size, Color color = interface_text,
              float spacing = 0.3F) const;
    [[nodiscard]] float width(const char* value, float size, float spacing = 0.3F) const;

private:
    [[nodiscard]] Font atlas(float size) const noexcept { return size > 32 ? display_ : body_; }
    Font body_{};
    Font display_{};
};

struct Button {
    Rectangle bounds{};
    UiAction action = UiAction::none;
    const char* title = "";
    std::optional<Upgrade> upgrade;
};

struct UiLayout {
    std::array<Button, 5> buttons{};
    std::size_t count = 0;
    [[nodiscard]] const Button* hovered(Vector2 mouse) const noexcept;
};

[[nodiscard]] UiLayout layout(Menu menu, const Simulation& simulation);
[[nodiscard]] bool is_front_page(Menu menu) noexcept;
void draw_panel(Rectangle bounds, Color fill = interface_panel, Color rim = {49, 73, 96, 255});
void draw_meter(Rectangle bounds, float amount, Color color);
void draw_buttons(const UiFont& font, const UiLayout& layout, Vector2 mouse);
void draw_front_page(const UiFont& font, Menu menu, float time, const char* audio_status, Rectangle bounds);
void draw_evolution(const UiFont& font, const Simulation& simulation);

}  // namespace abyss
