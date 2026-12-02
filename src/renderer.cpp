#include "renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace abyss {
namespace {

constexpr Color shallow_water{41, 130, 137, 255};
constexpr Color twilight_water{15, 52, 78, 255};
constexpr Color deep_water{6, 13, 32, 255};
constexpr Color water_mark{125, 183, 192, 48};
constexpr Color panel{5, 20, 32, 232};
constexpr Color text{219, 241, 236, 255};
constexpr Color caption{153, 196, 199, 255};
constexpr Color player_color{164, 247, 213, 255};
constexpr Color schooling_color{74, 177, 186, 255};
constexpr Color food_color{255, 202, 119, 255};
constexpr Color danger_color{255, 137, 118, 255};
constexpr std::array species_tints{
    player_color, schooling_color, Color{250, 211, 158, 255}, Color{197, 226, 99, 255},
    Color{250, 141, 105, 255}, Color{87, 191, 239, 255}, Color{240, 164, 216, 255},
    Color{199, 132, 214, 255}, Color{248, 182, 104, 255}, Color{183, 94, 112, 255},
    Color{114, 178, 160, 255}, Color{174, 155, 223, 255}, Color{185, 106, 230, 255},
};
static_assert(species_tints.size() == static_cast<std::size_t>(Species::count));

Vector2 draw_position(Vec2 position) {
    return {position.x, position.y};
}

Rectangle camera_view(Camera2D camera) {
    const Vector2 upper_left = GetScreenToWorld2D({0.0F, 0.0F}, camera);
    return {upper_left.x, upper_left.y, canvas_width / camera.zoom, canvas_height / camera.zoom};
}

void draw_water(const World& world, Rectangle view) {
    const auto water_color = [](float depth) {
        const float light = std::clamp(depth / 0.64F, 0.0F, 1.0F);
        const float dark = std::clamp((depth - 0.32F) / 0.58F, 0.0F, 1.0F);
        return ColorLerp(ColorLerp(shallow_water, twilight_water, light), deep_water, dark);
    };
    const int height = canvas_height;
    const auto sample = [&](int y) { return water_color((view.y + y * view.height / height) / world.size.y); };
    // Match palette to world depth, even while the viewport straddles a zone.
    for (int top = 0; top < height; top += 30) {
        const int bottom = std::min(top + 30, height);
        DrawRectangleGradientV(0, top, canvas_width, bottom - top, sample(top), sample(bottom));
    }
    const float surface_light = std::clamp(1.0F - view.y / (world.size.y * 0.36F), 0.0F, 1.0F);
    if (surface_light > 0.0F) {
        constexpr float spacing = 208.0F;
        const float drift = std::fmod(view.x * 0.26F, spacing);
        for (int beam = -1; beam <= canvas_width / spacing + 1; ++beam) {
            const float x = beam * spacing - drift;
            const float width = 20.0F + 7.0F * (beam & 3);
            const float end = std::min(static_cast<float>(height), 115.0F + surface_light * height);
            DrawTriangle({x, 0.0F}, {x + end * 0.40F, end}, {x + width, 0.0F},
                         Fade(Color{177, 248, 220, 255}, 0.09F * surface_light));
            DrawTriangle({x + 4, 0.0F}, {x + end * 0.38F, end * 0.75F}, {x + width * 0.58F, 0.0F},
                         Fade(Color{201, 253, 229, 255}, 0.06F * surface_light));
        }
    }
}

void draw_water_marks(Rectangle view, std::uint64_t tick) {
    for (const int spacing : {52, 117}) {
        const float parallax = spacing == 52 ? 0.55F : 0.85F;
        const int first_row = static_cast<int>(std::floor(view.y * parallax / spacing)) - 1;
        const int first_column = static_cast<int>(std::floor(view.x * parallax / spacing)) - 1;
        for (int row = first_row; row <= first_row + view.height / spacing + 3; ++row) {
            for (int column = first_column; column <= first_column + view.width / spacing + 3; ++column) {
                const auto noise = static_cast<std::uint32_t>(row) * 73856093u ^
                    static_cast<std::uint32_t>(column) * 19349663u;
                const float relative_x = (view.x * (1.0F - parallax)) + column * spacing;
                const float relative_y = (view.y * (1.0F - parallax)) + row * spacing;
                const float drift = static_cast<float>(std::sin(tick * 0.011 + noise % 37u)) * 4.5F;
                DrawCircleV({relative_x + noise % spacing + drift, relative_y + (noise >> 8) % spacing},
                            spacing == 52 ? 0.85F : 1.5F, Fade(water_mark, spacing == 52 ? 0.46F : 0.85F));
            }
        }
    }
}

void draw_seafloor(const World& world, Rectangle view, std::uint64_t tick) {
    if (view.y + view.height < world.size.y - 140.0F) return;
    const int first = std::max(0, static_cast<int>(view.x / 64.0F) - 1);
    for (int slot = first; slot * 64.0F < std::min(world.size.x, view.x + view.width + 64.0F); ++slot) {
        const float x = slot * 64.0F + 20;
        const float y = world.size.y - 2;
        const float height = 30.0F + (slot * 61 % 84);
        const float sway = static_cast<float>(std::sin(tick * 0.022 + slot * 0.7)) * 13.0F;
        constexpr Color coral{32, 69, 92, 130};
        const Vector2 stem{x + sway * 0.45F, y - height * 0.58F};
        DrawLineEx({x, y}, stem, 3, coral);
        DrawLineEx(stem, {x + sway, y - height}, 2, coral);
        DrawLineEx(stem, {x - 16 + sway * 0.66F, y - height * 0.82F}, 2, coral);
        DrawLineEx({x, y - height * 0.3F}, {x + 18 + sway, y - height * 0.68F}, 2, coral);
    }
}

void draw_world_edge(const World& world, Rectangle view) {
    constexpr Color outside{4, 13, 23, 255};
    const float right = view.x + view.width;
    const float bottom = view.y + view.height;
    DrawRectangleRec({view.x, view.y, std::max(0.0F, -view.x), view.height}, outside);
    DrawRectangleRec({world.size.x, view.y, std::max(0.0F, right - world.size.x), view.height}, outside);
    DrawRectangleRec({view.x, view.y, view.width, std::max(0.0F, -view.y)}, outside);
    DrawRectangleRec({view.x, world.size.y, view.width, std::max(0.0F, bottom - world.size.y)}, outside);
    DrawRectangleLinesEx({0.0F, 0.0F, world.size.x, world.size.y}, 4.0F, Color{68, 119, 132, 255});
}

void draw_fish(const Agent& agent, std::uint64_t tick, bool hitboxes) {
    const bool predator = species_parameters(agent.species).diet != Diet::peaceful;
    const bool boss = agent.species == Species::leviathan;
    Color tint = species_tints[static_cast<std::size_t>(agent.species)];
    if (agent.motion == Motion::hunting_player) tint = Color{255, 54, 61, 255};
    else if (agent.motion == Motion::fleeing) tint = ColorLerp(tint, RAYWHITE, 0.55F);
    const Color fish_color = ColorLerp(tint, deep_water, 0.23F);
    const Vec2 side{-agent.facing.y, agent.facing.x};
    const auto point = [&](float forward, float across) {
        return draw_position(agent.position + (agent.facing * forward + side * across) * agent.body_size);
    };
    const double swim_speed = std::sqrt(length_squared(agent.velocity));
    const double amplitude = std::min(0.27, 0.04 + swim_speed * 0.0014);
    const float tail_span = boss ? 0.95F : predator ? 0.66F : 0.57F;
    const float tail_end = agent.player() ? -1.74F : predator ? -1.88F : -1.52F;
    const auto tail_swing = static_cast<float>(std::sin(tick * (predator ? 0.16 : 0.25) + agent.id * 0.67) * amplitude);
    DrawTriangle(point(-0.58F, 0.0F), point(tail_end, -tail_span + tail_swing),
                 point(tail_end + 0.35F, tail_swing), Fade(tint, 0.80F));
    DrawTriangle(point(-0.58F, 0.0F), point(tail_end + 0.35F, tail_swing),
                 point(tail_end + (predator ? 0.22F : 0.0F), tail_span + tail_swing), Fade(tint, 0.64F));
    if (predator) {
        DrawTriangle(point(0.38F, -0.30F), point(-0.37F, -1.06F),
                     point(-0.65F, -0.27F), Fade(tint, 0.76F));
    }
    DrawTriangle(point(0.14F, 0.36F), point(-0.66F, 0.38F), point(-0.69F, 0.76F),
                 Fade(tint, predator ? 0.72F : 0.52F));
    const auto geometry = fish_geometry(agent.pose());
    DrawLineEx(draw_position(geometry.back), draw_position(geometry.front), geometry.body_radius * 2.0F, fish_color);
    DrawCircleV(draw_position(geometry.back), geometry.body_radius, fish_color);
    DrawCircleV(draw_position(geometry.front), geometry.body_radius, fish_color);
    const Color line = ColorLerp(tint, RAYWHITE, 0.40F);
    if (predator) {
        DrawLineEx(point(-0.67F, -0.20F), point(0.55F, -0.23F), 2.3F, Fade(line, 0.76F));
    } else {
        for (int spot = 0; spot < 3; ++spot) {
            DrawCircleV(point(-0.49F + 0.32F * spot, 0.15F),
                        std::max(1.0F, agent.body_size * (0.075F + spot * 0.015F)), line);
        }
    }
    DrawCircleV(point(0.66F, -0.15F), std::max(1.4F, agent.body_size * 0.13F), deep_water);
    DrawCircleV(point(0.70F, -0.17F), std::max(0.7F, agent.body_size * 0.045F), RAYWHITE);
    if (hitboxes) {
        DrawCircleLinesV(draw_position(geometry.back), geometry.body_radius, SKYBLUE);
        DrawCircleLinesV(draw_position(geometry.front), geometry.body_radius, SKYBLUE);
        DrawCircleLinesV(draw_position(geometry.mouth), geometry.mouth_radius, GOLD);
    }
    if (boss) DrawText("Leviathan", static_cast<int>(agent.position.x) - 44,
        static_cast<int>(agent.position.y - 1.12F * agent.body_size), 20, text);
}

void draw_hud(const Simulation& run) {
    DrawRectangleRec(school_panel, panel);
    DrawText(TextFormat("School  %zu / %zu", run.population(), Simulation::player_limit), 37, 32, 17, text);
    const float goal = run.growth_needed();
    DrawText(goal > 0 ? TextFormat("Level %u   Growth %.0f / %.0f", run.level(), run.growth(), goal)
                      : TextFormat("Level %u   Max growth", run.level()), 37, 58, 16, text);
    DrawRectangle(37, 79, 228, 4, Color{36, 65, 76, 255});
    const float growth_bar = goal == 0 ? 1.0F : std::min(1.0F, run.growth() / goal);
    DrawRectangle(37, 79, static_cast<int>(228 * growth_bar), 4, food_color);
    DrawText(TextFormat("Satiety  %.0f / %.0f", run.satiety(), Simulation::max_satiety), 37, 95, 16, text);
    DrawRectangle(37, 116, 228, 4, Color{36, 65, 76, 255});
    DrawRectangle(37, 116, static_cast<int>(228 * run.satiety() / Simulation::max_satiety), 4, player_color);
    DrawText("Sprint stamina", 37, 130, 16, text);
    DrawRectangle(37, 151, 228, 4, Color{36, 65, 76, 255});
    DrawRectangle(37, 151, static_cast<int>(228 * run.stamina() / run.effects().sprint_capacity), 4, SKYBLUE);

    const auto depth = run.world().depth_at(run.school_center());
    DrawRectangleRec(depth_panel, panel);
    DrawText(TextFormat("%s  /  %.0f%%", zone_parameters(zone_at(depth)).name, depth * 100), 677, 91, 15, caption);
    DrawRectangle(24, canvas_height - 48, MeasureText(controls_text, 16) + 28, 29, panel);
    DrawText(controls_text, 38, canvas_height - 41, 16, text);
}

void draw_run_overlay(const char* title, const char* message) {
    DrawRectangle(0, 0, canvas_width, canvas_height, Color{3, 10, 19, 190});
    DrawRectangle(219, 226, 522, 163, panel);
    DrawRectangle(219, 226, 522, 4, player_color);
    DrawText(title, 244, 250, 34, text);
    DrawText(message, 245, 296, 17, caption);
}

void draw_evolution(const Simulation& run) {
    DrawRectangle(0, 0, canvas_width, canvas_height, Color{3, 10, 19, 195});
    DrawRectangle(183, 89, 594, 383, panel);
    DrawRectangle(183, 89, 594, 4, player_color);
    DrawText(TextFormat("Level %u - School evolution", run.level()), 211, 102, 26, text);
    int y = 137;
    const auto list = [&](const char* prefix, auto matches) {
        std::string line = prefix;
        bool first = true;
        for (unsigned i = 1; i < static_cast<unsigned>(Species::count); ++i) {
            const auto species = static_cast<Species>(i);
            if (!matches(species)) continue;
            const auto name = species_parameters(species).name;
            const auto extended = line + (first ? " " : ", ") + name;
            if (MeasureText(extended.c_str(), 14) > 538) {
                DrawText(line.c_str(), 212, y, 14, caption);
                y += 17;
                line = name;
            } else {
                line = extended;
            }
            first = false;
        }
        if (first) line += " None";
        DrawText(line.c_str(), 212, y, 14, caption);
        y += 17;
    };
    list("Now you can eat:", [&](Species species) { return run.newly_edible(species); });
    list("Still dangerous:", [&](Species species) { return run.relation_to(species) == FoodRelation::danger; });
}

void draw_title() {
    DrawRectangleGradientH(0, 0, 660, canvas_height, Color{4, 16, 32, 251}, Color{4, 16, 32, 0});
    DrawRectangle(104, 126, 43, 2, player_color);
    DrawText("A SCHOOL SURVIVAL GAME", 160, 119, 16, caption);
    DrawTextEx(GetFontDefault(), "ABYSS", {98, 158}, 70, 4.5F, text);
    DrawTextEx(GetFontDefault(), "E V O L U T I O N", {107, 235}, 23, 2.0F, player_color);
    DrawText("Swim, feed and grow your school.", 104, 291, 16, text);
    DrawText("Dive together and eat the Leviathan.", 104, 315, 16, caption);
    DrawText("SUNLIGHT", 790, 194, 14, text);
    DrawText("TWILIGHT", 790, 303, 14, caption);
    DrawText("MIDNIGHT", 790, 412, 14, caption);
    DrawLineEx({774, 202}, {774, 419}, 1, Fade(caption, 0.54F));
    for (const float y : {202.0F, 311.0F, 420.0F}) DrawCircleV({774, y}, 3.0F, player_color);
}

void draw_feedback(std::span<const Feedback> entries, std::uint64_t tick, Rectangle view) {
    for (const auto& cue : entries) {
        const float age = static_cast<float>(tick - cue.tick) / CombatFeedback::lifetime;
        const auto position = draw_position(cue.position);
        if (cue.cue == Cue::none || age >= 1 || !CheckCollisionCircleRec(position, 28, view)) continue;
        const Color color = cue.cue == Cue::lost ? danger_color : cue.cue == Cue::meal ? food_color : player_color;
        DrawCircleLinesV(position, 8 + 18 * age, Fade(color, 1 - age));
    }
}

}  // namespace

void draw_frame(const Simulation& run, Camera2D camera, const ViewState& state,
                RenderTexture2D canvas, Rectangle viewport) {
    const auto& world = run.world();
    const auto tick = run.tick();
    const Rectangle view = camera_view(camera);
    BeginTextureMode(canvas);
    draw_water(world, view);
    BeginMode2D(camera);
    draw_water_marks(view, tick);
    draw_seafloor(world, view, tick);
    draw_world_edge(world, view);
    for (const auto& food : world.food) {
        const auto position = draw_position(food.position);
        if (food.active() && CheckCollisionCircleRec(position, Food::radius + 3.0F, view)) {
            const auto zone = zone_at(world.depth_at(food.position));
            const Color color = zone == Zone::midnight ? Color{250, 164, 215, 255}
                              : zone == Zone::twilight ? Color{255, 178, 130, 255} : food_color;
            DrawCircleV(position, Food::radius + 3.0F, Fade(color, 0.16F));
            DrawCircleV(position, Food::radius, color);
        }
    }
    for (const auto& fish : world.agents) {
        if (!CheckCollisionCircleRec(draw_position(fish.position), 2.0F * fish.body_size, view)) continue;
        draw_fish(fish, tick, state.hitboxes);
        if (fish.motion == Motion::hunting_player) {
            const Vector2 nose = draw_position(fish_geometry(fish.pose()).mouth);
            DrawLineEx({nose.x - 5, nose.y - 10}, {nose.x, nose.y - 5}, 2, danger_color);
            DrawLineEx({nose.x, nose.y - 5}, {nose.x + 5, nose.y - 10}, 2, danger_color);
        }
    }
    draw_feedback(state.feedback, tick, view);
    EndMode2D();

    if (state.menu != Menu::title && !run.game_over()) draw_hud(run);
    if (state.developer_info) {
        DrawRectangleRec(developer_panel, panel);
        const auto& config = run.execution();
        const auto backend = backend_names[static_cast<std::size_t>(config.backend)];
        DrawText(TextFormat("%s / %zu workers / %zu fish", backend.data(), config.workers, world.agents.size()),
                 670, 26, 14, text);
        DrawText(TextFormat("%d FPS / %.2f ms per tick", GetFPS(), state.last_tick_ms.value_or(0)),
                 670, 45, 14, caption);
    }
    switch (state.menu) {
    case Menu::title: draw_title(); break;
    case Menu::evolution: draw_evolution(run); break;
    case Menu::paused: draw_run_overlay("Paused", "Esc to resume."); break;
    case Menu::restart: draw_run_overlay("Restart?", "Your current school will be lost."); break;
    case Menu::victory: draw_run_overlay("Victory", "You ate the Leviathan. Keep exploring."); break;
    case Menu::extinct: draw_run_overlay("Game Over", "Your school has gone extinct."); break;
    case Menu::playing: break;
    }
    draw_buttons(layout(state.menu, run), state.mouse);
    EndTextureMode();

    BeginDrawing();
    ClearBackground(deep_water);
    DrawTexturePro(canvas.texture, {0, 0, static_cast<float>(canvas_width), -static_cast<float>(canvas_height)},
                   viewport, {}, 0, WHITE);
    EndDrawing();
}

}  // namespace abyss
