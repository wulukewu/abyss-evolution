#include "abyss/simulation.hpp"

#include <cstdlib>
#include <string>

#include <raylib.h>

namespace {

class GameWindow {
public:
    GameWindow() {
        InitWindow(800, 450, "Abyss: Evolution");
    }

    ~GameWindow() {
        if (IsWindowReady()) {
            CloseWindow();
        }
    }

    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
};

}  // namespace

int main() {
    const GameWindow window;
    if (!IsWindowReady()) {
        return EXIT_FAILURE;
    }

    abyss::Simulation simulation;
    simulation.step();
    const std::string tick_label = "Core tick: " + std::to_string(simulation.tick());

    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(Color{8, 24, 41, 255});
        DrawText("Abyss: Evolution", 48, 72, 40, RAYWHITE);
        DrawText("Phase 1 - Project Foundation", 48, 128, 22, SKYBLUE);
        DrawText(tick_label.c_str(), 48, 184, 20, RAYWHITE);
        DrawText("Esc or close the window to quit", 48, 370, 20, LIGHTGRAY);
        EndDrawing();
    }
}
