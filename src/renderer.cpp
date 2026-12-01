#include "renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace abyss {
namespace {

constexpr Color shallow_water{22, 75, 87, 255};
constexpr Color twilight_water{15, 42, 68, 255};
constexpr Color deep_water{9, 11, 31, 255};
constexpr Color water_mark{125, 183, 192, 48};
constexpr Color panel{5, 20, 32, 232};
constexpr Color text{219, 241, 236, 255};
constexpr Color caption{153, 196, 199, 255};
constexpr Color player_color{164, 247, 213, 255};
constexpr Color schooling_color{74, 177, 186, 255};
constexpr Color food_color{255, 202, 119, 255};

Vector2 draw_position(Vec2 position) {
    return {position.x, position.y};
}

Rectangle camera_view(Camera2D camera) {
    const Vector2 upper_left = GetScreenToWorld2D({0.0F, 0.0F}, camera);
    return {upper_left.x, upper_left.y, GetScreenWidth() / camera.zoom, GetScreenHeight() / camera.zoom};
}

void draw_water(const World& world, Rectangle view) {
    const float top_depth = std::clamp(view.y / world.size.y, 0.0F, 1.0F);
    const float bottom_depth = std::clamp((view.y + view.height) / world.size.y, 0.0F, 1.0F);
    const auto water_color = [](float depth) {
        return depth < 0.5F ? ColorLerp(shallow_water, twilight_water, depth * 2.0F)
                            : ColorLerp(twilight_water, deep_water, (depth - 0.5F) * 2.0F);
    };
    DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(), water_color(top_depth), water_color(bottom_depth));
}

void draw_water_marks(Rectangle view) {
    // 稀疏微粒固定在世界座標，讓相機移動時看得出水域正在平移。
    constexpr int spacing = 78;
    const int first_row = static_cast<int>(std::floor(view.y / spacing));
    const int last_row = static_cast<int>(std::floor((view.y + view.height) / spacing));
    const int first_column = static_cast<int>(std::floor(view.x / spacing));
    const int last_column = static_cast<int>(std::floor((view.x + view.width) / spacing));
    for (int row = first_row; row <= last_row; ++row) {
        for (int column = first_column; column <= last_column; ++column) {
            const int x = column * spacing + (row * 37 + column * 13) % spacing;
            const int y = row * spacing + (column * 29 + row * 13) % spacing;
            DrawCircle(x, y, 1.2F, water_mark);
        }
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

void draw_fish(const Agent& agent, std::uint64_t tick, bool controlled) {
    const Color body = agent.colony == player_colony ? player_color : schooling_color;
    const Color normal = agent.species == Species::apex_predator ? Color{229, 103, 188, 255}
                           : agent.species == Species::hunter ? Color{245, 123, 96, 255} : body;
    const Color fish_color = agent.hurt_ticks != 0 ? ColorLerp(normal, RAYWHITE, 0.55F) : normal;
    const Vec2 side{-agent.facing.y, agent.facing.x};
    const auto point = [&](float forward, float across) {
        return draw_position(agent.position + (agent.facing * forward + side * across) * agent.body_size);
    };
    const double swim_speed = std::sqrt(length_squared(agent.velocity));
    const double amplitude = std::min(0.24, 0.03 + swim_speed * 0.0015);
    const auto tail_swing = static_cast<float>(std::sin(tick * 0.23 + agent.id * 0.67) * amplitude);

    if (controlled) {
        const float radius = agent.body_size * 1.50F;
        DrawRing(draw_position(agent.position), radius - 1.5F, radius, 0.0F, 360.0F, 32, Fade(body, 0.36F));
    }

    DrawTriangle(point(-0.65F, 0.0F), point(-1.72F, -0.54F + tail_swing),
                 point(-1.72F, 0.54F + tail_swing), Fade(fish_color, 0.78F));
    const auto geometry = fish_geometry(agent.pose());
    DrawLineEx(draw_position(geometry.back), draw_position(geometry.front), geometry.body_radius * 2.0F, fish_color);
    DrawCircleV(draw_position(geometry.back), geometry.body_radius, fish_color);
    DrawCircleV(draw_position(geometry.front), geometry.body_radius, fish_color);
    if (agent.bite_ticks != 0) {
        DrawCircleV(draw_position(geometry.mouth), geometry.mouth_radius, Color{255, 226, 149, 255});
    }
    if (agent.fed_ticks != 0) {
        DrawCircleLinesV(draw_position(geometry.mouth), geometry.mouth_radius + 2.0F, Color{142, 242, 189, 255});
    }
    DrawLineEx(point(-0.48F, 0.15F), point(0.44F, 0.22F), 1.4F, Fade(deep_water, 0.42F));
    DrawCircleV(point(0.62F, -0.13F), std::max(1.3F, agent.body_size * 0.12F), deep_water);
}

void draw_hud(const Agent& player, std::size_t agent_count, bool developer_info) {
    DrawRectangle(24, 22, 278, 138, panel);
    DrawRectangle(24, 22, 3, 138, player_color);
    DrawText("ABYSS: EVOLUTION", 39, 35, 22, text);
    DrawText(TextFormat("ENERGY  %4.1f", player.energy), 39, 66, 16, text);
    DrawRectangle(39, 87, 244, 5, Color{36, 65, 76, 255});
    DrawRectangle(39, 87, static_cast<int>(244 * player.energy / Simulation::max_energy), 5, player_color);
    DrawText(TextFormat("HEALTH  %.0f / %.0f", player.health, max_health(player)), 39, 100, 16, text);
    DrawRectangle(39, 121, 244, 5, Color{53, 52, 65, 255});
    DrawRectangle(39, 121, static_cast<int>(244 * player.health / max_health(player)), 5, Color{255, 171, 143, 255});
    DrawText(TextFormat("SIZE  %.1f    FED  %llu", player.body_size,
                        static_cast<unsigned long long>(player.food_eaten)), 39, 136, 16, caption);

    if (!developer_info) {
        const char* stats = TextFormat("%d FPS  /  %zu AGENTS", GetFPS(), agent_count);
        const int stats_width = MeasureText(stats, 16);
        DrawRectangle(GetScreenWidth() - stats_width - 54, 22, stats_width + 30, 35, panel);
        DrawText(stats, GetScreenWidth() - stats_width - 39, 32, 16, caption);
    }

    constexpr const char* controls = "Mouse swim / LMB hunt or clear / Hold RMB regroup / Space boost / Esc pause / F hitboxes / F3 stats";
    const int controls_width = MeasureText(controls, 16);
    DrawRectangle(24, GetScreenHeight() - 48, controls_width + 28, 29, panel);
    DrawText(controls, 38, GetScreenHeight() - 41, 16, text);
}

void draw_objective(const Progress& progress, bool demo) {
    constexpr int x = 660;
    DrawRectangle(x, 72, 276, 126, panel);
    DrawText(demo ? "DEMO SCENARIO" : "PRIMARY OBJECTIVE", x + 13, 84, 16, caption);
    if (progress.reached(Milestone::deep_survival)) {
        DrawText("Deep survival achieved", x + 13, 111, 20, player_color);
        DrawText("Keep exploring the ocean.", x + 13, 142, 16, text);
    } else {
        DrawText("Survive in Midnight", x + 13, 107, 20, text);
        DrawText("3 members incl. leader / 26+ energy", x + 13, 136, 14, caption);
        DrawText(TextFormat("%.1f / %.0f s", progress.midnight_ticks * Simulation::step_seconds,
                            Simulation::survival_ticks * Simulation::step_seconds),
                 x + 13, 161, 19, player_color);
    }
    if (progress.latest) {
        DrawRectangle(x, 206, 276, 28, panel);
        DrawText(milestone_name(*progress.latest), x + 13, 212, 15, text);
    }
}

void draw_run_overlay(const char* title, const char* message) {
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{3, 10, 19, 190});
    DrawRectangle(219, 226, 522, 163, panel);
    DrawRectangle(219, 226, 522, 4, player_color);
    DrawText(title, 244, 250, 34, text);
    DrawText(message, 245, 296, 17, caption);
}

void draw_evolution() {
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{3, 10, 19, 195});
    DrawRectangle(183, 132, 594, 340, panel);
    DrawRectangle(183, 132, 594, 4, player_color);
    DrawText("Colony evolution", 211, 153, 30, text);
    DrawText("World paused. Click a card or press 1-3.", 212, 191, 17, caption);
}

const char* species_name(Species species) {
    switch (species) {
    case Species::reef_swimmer: return "Reef swimmer";
    case Species::schooling_fish: return "Schooling fish";
    case Species::hunter: return "Hunter";
    case Species::apex_predator: return "Apex predator";
    }
    return "Fish";
}

void draw_fish_feedback(const Agent& agent, bool targeted, bool hovered, bool hitboxes) {
    const auto geometry = fish_geometry(agent.pose());
    if (targeted || hovered) {
        const float radius = agent.body_size * 1.60F;
        for (int quadrant = 0; quadrant < 4; ++quadrant) {
            const float angle = quadrant * 90.0F + 22.5F;
            DrawRing(draw_position(agent.position), radius - 2.0F, radius, angle, angle + 45.0F, 12,
                     targeted ? Color{255, 157, 104, 255} : Color{207, 235, 227, 160});
        }
    }
    if (targeted || agent.hurt_ticks != 0) {
        DrawRectangleV({agent.position.x - 22.0F, agent.position.y - agent.body_size - 15.0F}, {44, 4}, panel);
        DrawRectangleV({agent.position.x - 22.0F, agent.position.y - agent.body_size - 15.0F},
                       {44.0F * agent.health / max_health(agent), 4}, Color{255, 163, 109, 255});
    }
    if (hitboxes) {
        constexpr Color outline{128, 237, 238, 255};
        const Vec2 normal{-agent.facing.y * geometry.body_radius, agent.facing.x * geometry.body_radius};
        DrawCircleLinesV(draw_position(geometry.back), geometry.body_radius, outline);
        DrawCircleLinesV(draw_position(geometry.front), geometry.body_radius, outline);
        DrawLineV(draw_position(geometry.back + normal), draw_position(geometry.front + normal), outline);
        DrawLineV(draw_position(geometry.back - normal), draw_position(geometry.front - normal), outline);
        DrawCircleLinesV(draw_position(geometry.mouth), geometry.mouth_radius, GOLD);
    }
}

}  // namespace

void draw_frame(const Simulation& simulation, Camera2D camera, const ViewState& state) {
    const World& world = simulation.world();
    const Agent* leader = simulation.leader();
    const auto tick = simulation.tick();
    const Rectangle view = camera_view(camera);
    BeginDrawing();
    draw_water(world, view);
    BeginMode2D(camera);
    draw_water_marks(view);
    draw_world_edge(world, view);

    for (const Carcass& carcass : world.carcasses) {
        const Vector2 center = draw_position(carcass.position);
        if (CheckCollisionCircleRec(center, carcass.radius + 9.0F, view)) {
            DrawCircleV(center, carcass.radius + 5.0F, Color{200, 133, 73, 60});
            DrawCircleV(center, carcass.radius, Color{242, 174, 97, 255});
            DrawCircleLinesV(center, carcass.radius + 3.0F, Color{255, 216, 147, 255});
        }
    }
    for (const Food& food : world.food) {
        const Vector2 center = draw_position(food.position);
        if (food.active() && CheckCollisionCircleRec(center, Food::radius + 3.0F, view)) {
            const Zone zone = zone_at(world.depth_at(food.position));
            const Color color = zone == Zone::midnight ? Color{250, 164, 215, 255}
                              : zone == Zone::twilight ? Color{255, 178, 130, 255} : food_color;
            DrawCircleV(center, Food::radius + 3.0F, Fade(color, 0.16F));
            DrawCircleV(center, Food::radius, color);
        }
    }
    for (const Agent& agent : world.agents) {
        if (&agent != leader && CheckCollisionCircleRec(draw_position(agent.position),
                                                       2.0F * agent.body_size, view)) {
            draw_fish(agent, tick, false);
            draw_fish_feedback(agent, agent.id == simulation.attack_target(), agent.id == state.hover, state.hitboxes);
        }
    }
    if (leader) {
        if (simulation.regrouping()) {
            const float radius = leader->body_size * 1.95F;
            DrawRing(draw_position(leader->position), radius - 1.5F, radius, 25, 155, 24, Fade(player_color, 0.56F));
            DrawRing(draw_position(leader->position), radius - 1.5F, radius, 205, 335, 24, Fade(player_color, 0.56F));
        }
        if (state.menu == Menu::playing && state.destination &&
            length_squared(*state.destination - leader->position) > 16.0 * 16.0) {
            const Vector2 marker = draw_position(*state.destination);
            DrawCircleLinesV(marker, 5.0F / camera.zoom, Fade(player_color, 0.60F));
            DrawCircleV(marker, 1.4F / camera.zoom, player_color);
        }
        if (simulation.boosting()) {
            const Vec2 side{-leader->facing.y, leader->facing.x};
            for (float lane : {-0.7F, 0.0F, 0.7F}) {
                const Vec2 start = leader->position +
                    (side * lane - leader->facing * 1.55F) * leader->body_size;
                const Vec2 end = start - leader->facing * (31.0F - std::abs(lane) * 17.0F);
                DrawLineEx(draw_position(start), draw_position(end), 2.4F, Fade(player_color, 0.54F));
            }
        }
        draw_fish(*leader, tick, true);
        draw_fish_feedback(*leader, false, false, state.hitboxes);
    }
    EndMode2D();
    if (leader) {
        draw_hud(*leader, world.agents.size(), state.developer_info);
        const float depth = world.depth_at(leader->position);
        DrawText(TextFormat("%s  /  %.0f%% depth", zone_parameters(zone_at(depth)).name, depth * 100.0F),
                 32, 165, 16, text);
        const char* evolution = simulation.evolution_complete() ? "EVOLVED" :
            TextFormat("EP %llu", static_cast<unsigned long long>(simulation.evolution_points()));
        DrawText(TextFormat("COLONY %zu  /  %s  /  BREED %s", simulation.population(), evolution,
                            simulation.reproduction_enabled() ? "ON" : "OFF"), 32, 183, 16, text);
        const char* intent = simulation.regrouping() ? "REGROUP" : simulation.attack_target() ? "ATTACK" : "FORAGE";
        DrawText(intent, 32, 201, 16, player_color);
        if (simulation.boosting()) {
            DrawText("BOOST", 129, 201, 16, player_color);
        }
        draw_objective(simulation.progress(), state.demo);
        if (const auto* target = simulation.find_agent(simulation.attack_target())) {
            DrawRectangle(660, 241, 276, 54, panel);
            const bool visible = CheckCollisionCircleRec(draw_position(target->position), target->body_size, view);
            DrawText(TextFormat("%s  HP %.0f%s", species_name(target->species), target->health,
                                visible ? "" : " (offscreen)"), 672, 249, 15, text);
            DrawText(leader->bite_cooldown != 0 ? "Bite recovering" :
                     leader->energy <= 3.0F ? "Too little energy to bite" : "Swim mouth-first to land a bite",
                     672, 271, 14, caption);
        }
    }
    if (state.notice && leader) {
        const auto& zone = zone_parameters(*state.notice);
        DrawRectangle(216, 469, 528, 62, panel);
        DrawText(zone.name, 232, 476, 21, text);
        DrawText(zone.description, 232, 504, 16, caption);
    }
    if (state.menu == Menu::extinct) {
        draw_run_overlay("Game Over", "Your colony is extinct. Restart with one fish.");
        if (state.demo) {
            DrawText("DEMO SCENARIO", 246, 205, 17, caption);
        }
    } else if (state.menu == Menu::restart) {
        draw_run_overlay("Restart this run?", "The current colony and progress will be lost.");
    } else if (state.menu == Menu::paused) {
        draw_run_overlay("Paused", "The ocean, cooldowns and survival timer are frozen.");
    } else if (state.menu == Menu::evolution) {
        draw_evolution();
    }
    draw_buttons(layout(state.menu, simulation), GetMousePosition());
    if (state.menu == Menu::playing) {
        if (const auto* hovered = simulation.find_agent(state.hover); hovered && leader) {
            const Vector2 mouse = GetMousePosition();
            const char* label = hovered->colony == player_colony ? "Your colony" :
                TextFormat("Hunt %s  /  HP %.0f", species_name(hovered->species), hovered->health);
            const int width = MeasureText(label, 15) + 18;
            const int x = std::min(static_cast<int>(mouse.x) + 13, GetScreenWidth() - width - 8);
            const int y = std::min(static_cast<int>(mouse.y) + 17, 530);
            DrawRectangle(x, y, width, 24, panel);
            DrawText(label, x + 9, y + 5, 15, text);
        }
    }
    if (state.message) {
        const int width = MeasureText(state.message, 17) + 30;
        const int x = (GetScreenWidth() - width) / 2;
        const int y = state.menu == Menu::evolution ? 486 : 404;
        DrawRectangle(x, y, width, 30, panel);
        DrawText(state.message, x + 15, y + 7, 17, player_color);
    }
    if (state.developer_info) {
        const auto& config = simulation.execution();
        constexpr int x = 660;
        DrawRectangle(x, 22, 276, 44, panel);
        DrawText(TextFormat("SIM %s  /  %zu workers", backend_names[static_cast<std::size_t>(config.backend)].data(),
                            config.workers), x + 12, 27, 16, text);
        const char* tick = state.last_tick_ms ? TextFormat("%.3f ms/tick", *state.last_tick_ms) : "tick: --";
        DrawText(TextFormat("%d FPS / %zu fish / %s", GetFPS(), world.agents.size(), tick),
                 x + 12, 46, 15, caption);
    }
    EndDrawing();
}

}  // namespace abyss
