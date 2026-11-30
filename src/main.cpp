#include "abyss/simulation.hpp"
#include "renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#include <raylib.h>

namespace {

constexpr int window_width = 960;
constexpr int window_height = 600;
enum class Demo { none, midnight, extinction };

class GameWindow {
public:
    GameWindow() {
        InitWindow(window_width, window_height, "Abyss: Evolution");
        SetExitKey(KEY_NULL);
    }

    ~GameWindow() {
        if (IsWindowReady()) {
            CloseWindow();
        }
    }

    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
};

abyss::Simulation start_run(Demo demo) {
    if (demo == Demo::none) {
        return abyss::Simulation{};
    }
    using namespace abyss;
    World world{{2400.0F, 1800.0F}, {}};
    world.agents.push_back({1, Species::reef_swimmer, {1200.0F, 1520.0F}, {}, 0.01F, 14.0F});
    world.agents.back().colony = player_colony;
    if (demo == Demo::midnight) {
        world.agents.push_back({2, Species::reef_swimmer, {1200.0F, 1520.0F}, {}, 100.0F, 20.0F});
        world.agents.push_back({3, Species::reef_swimmer, {1145.0F, 1510.0F}, {}, 100.0F, 20.0F});
        world.agents.push_back({4, Species::reef_swimmer, {1255.0F, 1530.0F}, {}, 100.0F, 20.0F});
        for (Agent& agent : world.agents) {
            agent.colony = player_colony;
        }
        world.food.assign(8, Food{{1200.0F, 1520.0F}});
    }
    Simulation simulation(std::move(world));
    simulation.set_reproduction_enabled(false);
    return simulation;
}

Camera2D initial_camera(const abyss::Simulation& simulation) {
    const auto position = simulation.leader()->position;
    return {{window_width / 2.0F, window_height / 2.0F}, {position.x, position.y}, 0.0F, 1.0F};
}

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

abyss::UiAction keyboard_action(abyss::Menu menu) {
    using namespace abyss;
    if (IsKeyPressed(KEY_Q)) return UiAction::quit;
    switch (menu) {
    case Menu::playing:
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::pause;
        if (IsKeyPressed(KEY_B)) return UiAction::breed;
        break;
    case Menu::paused:
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::resume;
        if (IsKeyPressed(KEY_R)) return UiAction::restart;
        break;
    case Menu::restart:
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::cancel;
        if (IsKeyPressed(KEY_R)) return UiAction::confirm;
        break;
    case Menu::extinct:
        if (IsKeyPressed(KEY_R)) return UiAction::confirm;
        break;
    case Menu::evolution:
        if (IsKeyPressed(KEY_ONE)) return UiAction::choice1;
        if (IsKeyPressed(KEY_TWO)) return UiAction::choice2;
        if (IsKeyPressed(KEY_THREE)) return UiAction::choice3;
        break;
    }
    return UiAction::none;
}

}  // namespace

int main(int argc, char** argv) {
    using namespace abyss;
    Demo demo = Demo::none;
    if (argc == 2 && std::string_view(argv[1]) == "--demo=midnight") {
        demo = Demo::midnight;
    } else if (argc == 2 && std::string_view(argv[1]) == "--demo=extinction") {
        demo = Demo::extinction;
    } else if (argc != 1) {
        std::cerr << "Usage: abyss [--demo=midnight | --demo=extinction]\n";
        return EXIT_FAILURE;
    }
    const GameWindow window;
    if (!IsWindowReady()) {
        return EXIT_FAILURE;
    }

    auto simulation = start_run(demo);
    Camera2D camera = initial_camera(simulation);
    double accumulator = 0.0;
    constexpr int max_steps_per_frame = 8;
    constexpr double step_seconds = abyss::Simulation::step_seconds;
    std::array<bool, 3> introduced{};
    std::optional<abyss::Zone> notice;
    std::uint64_t notice_until = 0;
    bool boost_requested = false;
    bool paused = false;
    bool confirm_restart = false;
    bool hitboxes = false;
    bool previously_focused = false;
    std::string message;
    double message_until = 0.0;
    const auto tell = [&](const char* text) {
        message = text;
        message_until = GetTime() + 2.0;
    };
    const auto current_menu = [&] {
        if (simulation.game_over()) return Menu::extinct;
        if (confirm_restart) return Menu::restart;
        if (paused) return Menu::paused;
        return simulation.evolution_options().empty() ? Menu::playing : Menu::evolution;
    };

    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        const bool focused = IsWindowFocused();
        if (!focused && previously_focused) {
            paused = true;
            confirm_restart = false;
            simulation.clear_attack();
            boost_requested = false;
            accumulator = 0.0;
            tell("Focus lost: paused and hunt cleared");
        }
        previously_focused = focused;
        const Vector2 mouse = GetMousePosition();
        const Menu menu = current_menu();
        const UiLayout buttons = layout(menu, simulation);
        const Button* hovered_button = buttons.hovered(mouse);
        const bool clicked = focused && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        const UiAction action = clicked && hovered_button ? hovered_button->action
            : focused ? keyboard_action(menu) : UiAction::none;
        if (action == UiAction::quit) {
            break;
        }
        if (focused && IsKeyPressed(KEY_F)) {
            hitboxes = !hitboxes;
        }
        switch (action) {
        case UiAction::breed:
            simulation.set_reproduction_enabled(!simulation.reproduction_enabled());
            tell(simulation.reproduction_enabled() ? "Breeding enabled" : "Breeding paused");
            break;
        case UiAction::pause: paused = true; break;
        case UiAction::resume: paused = false; break;
        case UiAction::restart: confirm_restart = true; break;
        case UiAction::cancel: confirm_restart = false; break;
        case UiAction::confirm:
            demo = Demo::none;
            simulation = start_run(demo);
            camera = initial_camera(simulation);
            introduced = {};
            notice.reset();
            notice_until = 0;
            paused = false;
            confirm_restart = false;
            tell("New colony");
            break;
        case UiAction::choice1:
        case UiAction::choice2:
        case UiAction::choice3: {
            const auto choices = simulation.evolution_options();
            const auto index = static_cast<std::size_t>(action) - static_cast<std::size_t>(UiAction::choice1);
            if (index < choices.size() && simulation.choose_upgrade(choices[index])) {
                tell(TextFormat("Evolved: %s", upgrade_info(choices[index]).name));
            }
            break;
        }
        case UiAction::none:
        case UiAction::quit:
            break;
        }
        const double frame_seconds = GetFrameTime();
        const double elapsed = std::isfinite(frame_seconds)
            ? std::clamp(frame_seconds, 0.0, max_steps_per_frame * step_seconds)
            : 0.0;
        const auto mouse_in_world = [&] {
            return focused && IsCursorOnScreen() && !over_hud(mouse) &&
                !(simulation.tick() < notice_until && CheckCollisionPointRec(mouse, {216, 469, 528, 62}));
        };
        if (menu == Menu::playing && action == UiAction::none && focused) {
            const bool has_mouse = mouse_in_world();
            const bool regroup = has_mouse && IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
            if (regroup && simulation.attack_target()) {
                simulation.clear_attack();
                tell("Hunt withdrawn");
            } else if (clicked && has_mouse && !regroup) {
                const AgentId id = pick_fish(simulation.world(), mouse, camera);
                if (id == 0) {
                    if (simulation.attack_target()) tell("Hunt cleared");
                    simulation.clear_attack();
                } else if (simulation.order_attack(id)) {
                    tell("Hunt ordered: steer your leader mouth-first");
                } else {
                    const Agent* fish = simulation.find_agent(id);
                    tell(fish && fish->colony == player_colony ? "That fish is in your colony" : "Target out of command range");
                }
            }
            const Vector2 aim = GetScreenToWorld2D(mouse, camera);
            boost_requested = has_mouse && (boost_requested || IsKeyPressed(KEY_SPACE));
            accumulator += elapsed;
            for (int steps = 0; steps < max_steps_per_frame && accumulator >= step_seconds && simulation.leader() &&
                                simulation.evolution_options().empty(); ++steps) {
                const AgentId previous_leader = simulation.leader()->id;
                simulation.step(PlayerInput{has_mouse ? Vec2{aim.x, aim.y} : simulation.leader()->position,
                                            boost_requested, regroup});
                if (simulation.leader() && simulation.leader()->id != previous_leader) {
                    tell("A surviving member is now leading");
                }
                boost_requested = false;
                accumulator -= step_seconds;
            }
        } else {
            accumulator = 0.0;
            boost_requested = false;
        }
        if (const auto* leader = simulation.leader()) {
            if (current_menu() == Menu::playing) {
                follow_player(camera, simulation.world(), *leader, simulation.population(), elapsed);
            }
            const auto zone = abyss::zone_at(simulation.world().depth_at(leader->position));
            const auto index = static_cast<std::size_t>(zone);
            if (!introduced[index]) {
                introduced[index] = true;
                notice = zone;
                notice_until = simulation.tick() + 160;
            }
        }

        const Menu visible_menu = current_menu();
        const AgentId hover = visible_menu == Menu::playing && mouse_in_world()
            ? pick_fish(simulation.world(), mouse, camera) : 0;
        const Agent* fish = simulation.find_agent(hover);
        const bool hand = layout(visible_menu, simulation).hovered(mouse) ||
            (fish && simulation.leader() && can_bite(*simulation.leader(), *fish));
        SetMouseCursor(hand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
        draw_frame(simulation, camera, {visible_menu, simulation.tick() < notice_until ? notice : std::nullopt,
            hover, GetTime() < message_until ? message.c_str() : nullptr, demo != Demo::none, hitboxes});
    }
}
