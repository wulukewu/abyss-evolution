#pragma once

#include "abyss/simulation.hpp"
#include "ui.hpp"

namespace abyss {

void draw_landmarks(const World& world, Rectangle view, float time);
void draw_landmark_marker(const UiFont& font, const World& world, Vec2 school, Camera2D camera,
                          Rectangle view, Rectangle hud);

}  // namespace abyss
