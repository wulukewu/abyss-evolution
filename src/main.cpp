#include "abyss/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <raylib.h>

namespace {

constexpr int window_width = 960;
constexpr int window_height = 600;

class GameWindow {
public:
    GameWindow() {
        InitWindow(window_width, window_height, "Abyss: Evolution");
    }

    ~GameWindow() {
        if (IsWindowReady()) {
            CloseWindow();
        }
    }

    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
};

void follow_player(Camera2D& camera, const abyss::World& world, const abyss::Agent& player,
                   double frame_seconds) {
    const float padding_x = std::min(camera.offset.x / camera.zoom, world.size.x / 2.0F);
    const float padding_y = std::min(camera.offset.y / camera.zoom, world.size.y / 2.0F);
    const float target_x = std::clamp(player.position.x, padding_x, world.size.x - padding_x);
    const float target_y = std::clamp(player.position.y, padding_y, world.size.y - padding_y);
    const auto smoothing = static_cast<float>(1.0 - std::exp(-5.0 * frame_seconds));
    camera.target.x += (target_x - camera.target.x) * smoothing;
    camera.target.y += (target_y - camera.target.y) * smoothing;
}

}  // namespace

int main() {
    const GameWindow window;
    if (!IsWindowReady()) {
        return EXIT_FAILURE;
    }

    abyss::Simulation simulation;
    Camera2D camera{
        {window_width / 2.0F, window_height / 2.0F},
        {simulation.player().position.x, simulation.player().position.y},
        0.0F,
        1.0F,
    };
    double accumulator = 0.0;
    constexpr int max_steps_per_frame = 8;
    constexpr double step_seconds = abyss::Simulation::step_seconds;

    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        const double frame_seconds = GetFrameTime();
        const double elapsed = std::isfinite(frame_seconds)
            ? std::clamp(frame_seconds, 0.0, max_steps_per_frame * step_seconds)
            : 0.0;
        accumulator += elapsed;
        const bool has_mouse = IsWindowFocused() && IsCursorOnScreen();
        const Vector2 aim = GetScreenToWorld2D(GetMousePosition(), camera);
        for (int steps = 0; steps < max_steps_per_frame && accumulator >= step_seconds; ++steps) {
            simulation.step(has_mouse ? abyss::Vec2{aim.x, aim.y} : simulation.player().position);
            accumulator -= step_seconds;
        }
        follow_player(camera, simulation.world(), simulation.player(), elapsed);

        BeginDrawing();
        ClearBackground(Color{8, 24, 41, 255});
        BeginMode2D(camera);
        const auto& world = simulation.world();
        DrawRectangleLinesEx({0.0F, 0.0F, world.size.x, world.size.y}, 3.0F, DARKBLUE);
        for (const auto& food : world.food) {
            if (food.active()) {
                DrawCircleV({food.position.x, food.position.y}, abyss::Food::radius, GOLD);
            }
        }
        for (const auto& agent : world.agents) {
            const Color color = agent.species == abyss::Species::player ? RAYWHITE : SKYBLUE;
            DrawCircleV({agent.position.x, agent.position.y}, agent.body_size, color);
        }
        EndMode2D();
        DrawText("Move the mouse to swim  /  Esc to quit", 24, 24, 20, RAYWHITE);
        DrawText(TextFormat("Energy %0.1f  /  Size %0.1f", simulation.player().energy,
                            simulation.player().body_size), 24, 56, 20, RAYWHITE);
        EndDrawing();
    }
}
