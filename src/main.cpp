#include "abyss/simulation.hpp"
#include "renderer.hpp"

#include <algorithm>
#include <array>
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
                   std::size_t population, double frame_seconds) {
    constexpr float edge_reveal = 56.0F;
    const auto smoothing = static_cast<float>(1.0 - std::exp(-5.0 * frame_seconds));
    const float minimum_zoom = abyss::zone_at(world.depth_at(player.position)) == abyss::Zone::midnight ? 0.85F : 0.76F;
    const float target_zoom = std::clamp(1.0F - static_cast<float>(population - 1) * 0.025F, minimum_zoom, 1.0F);
    camera.zoom += (target_zoom - camera.zoom) * smoothing;
    const float padding_x = std::clamp(camera.offset.x / camera.zoom - edge_reveal, 0.0F, world.size.x / 2.0F);
    const float padding_y = std::clamp(camera.offset.y / camera.zoom - edge_reveal, 0.0F, world.size.y / 2.0F);
    const float target_x = std::clamp(player.position.x, padding_x, world.size.x - padding_x);
    const float target_y = std::clamp(player.position.y, padding_y, world.size.y - padding_y);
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
        {simulation.leader()->position.x, simulation.leader()->position.y},
        0.0F,
        1.0F,
    };
    double accumulator = 0.0;
    constexpr int max_steps_per_frame = 8;
    constexpr double step_seconds = abyss::Simulation::step_seconds;
    std::array<bool, 3> introduced{};
    std::optional<abyss::Zone> notice;
    std::uint64_t notice_until = 0;
    bool boost_requested = false;

    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        const double frame_seconds = GetFrameTime();
        const double elapsed = std::isfinite(frame_seconds)
            ? std::clamp(frame_seconds, 0.0, max_steps_per_frame * step_seconds)
            : 0.0;
        accumulator += elapsed;
        const bool has_mouse = IsWindowFocused() && IsCursorOnScreen();
        const Vector2 aim = GetScreenToWorld2D(GetMousePosition(), camera);
        constexpr std::array choice_keys{KEY_ONE, KEY_TWO, KEY_THREE};
        const auto offers = simulation.evolution_options();
        if (!offers.empty()) {
            boost_requested = false;
            for (std::size_t index = 0; index < offers.size(); ++index) {
                if (IsKeyPressed(choice_keys[index])) {
                    static_cast<void>(simulation.choose_upgrade(offers[index]));
                    break;
                }
            }
            accumulator = 0.0;
        } else if (!simulation.game_over()) {
            if (IsKeyPressed(KEY_B)) {
                simulation.set_reproduction_enabled(!simulation.reproduction_enabled());
            }
            boost_requested = boost_requested || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        }
        for (int steps = 0; steps < max_steps_per_frame && accumulator >= step_seconds && simulation.leader() &&
                            simulation.evolution_options().empty(); ++steps) {
            simulation.step(abyss::PlayerInput{
                has_mouse ? abyss::Vec2{aim.x, aim.y} : simulation.leader()->position,
                boost_requested,
                IsWindowFocused() && IsMouseButtonDown(MOUSE_BUTTON_RIGHT),
            });
            boost_requested = false;
            accumulator -= step_seconds;
        }
        if (const auto* leader = simulation.leader()) {
            follow_player(camera, simulation.world(), *leader, simulation.population(), elapsed);
            const auto zone = abyss::zone_at(simulation.world().depth_at(leader->position));
            const auto index = static_cast<std::size_t>(zone);
            if (!introduced[index]) {
                introduced[index] = true;
                notice = zone;
                notice_until = simulation.tick() + 160;
            }
        }

        abyss::draw_frame(simulation, camera, simulation.tick() < notice_until ? notice : std::nullopt);
    }
}
