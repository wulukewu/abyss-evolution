#include "renderer.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace abyss;

class GameWindow {
public:
    GameWindow() {
        SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
        InitWindow(canvas_width, canvas_height, "Abyss: Evolution");
        SetWindowMinSize(640, 400);
        SetExitKey(KEY_NULL);
    }
    ~GameWindow() { CloseWindow(); }
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
};

class GameCanvas {
public:
    GameCanvas() : target(LoadRenderTexture(canvas_width, canvas_height)) {
        if (!IsRenderTextureValid(target)) throw std::runtime_error("Cannot create the game canvas");
        SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
    }
    ~GameCanvas() { UnloadRenderTexture(target); }
    GameCanvas(const GameCanvas&) = delete;
    GameCanvas& operator=(const GameCanvas&) = delete;
    RenderTexture2D target;
};

Rectangle viewport_for_window() {
    const float width = static_cast<float>(std::max(1, GetScreenWidth()));
    const float height = static_cast<float>(std::max(1, GetScreenHeight()));
    const float scale = std::min(width / canvas_width, height / canvas_height);
    const float view_width = canvas_width * scale;
    const float view_height = canvas_height * scale;
    return {(width - view_width) * 0.5F, (height - view_height) * 0.5F, view_width, view_height};
}

Camera2D initial_camera(const Simulation& run) {
    const auto center = run.school_center();
    return {{canvas_width / 2.0F, canvas_height / 2.0F}, {center.x, center.y}, 0, 1};
}

void follow_school(Camera2D& camera, const Simulation& run, float elapsed) {
    const Vec2 center = run.school_center();
    const float smoothing = 1.0F - std::exp(-5.0F * elapsed);
    float zoom = std::max(0.57F, 1.0F - static_cast<float>(run.population() - 1) * 0.013F
        - (run.body_size() - 14.0F) * 0.0018F);
    if (zone_at(run.world().depth_at(center)) == Zone::midnight) {
        zoom = std::max(0.45F, zoom / std::sqrt(run.effects().perception));
    }
    camera.zoom += (zoom - camera.zoom) * smoothing;
    camera.target.x += (center.x - camera.target.x) * smoothing;
    camera.target.y += (center.y - camera.target.y) * smoothing;
}

UiAction keyboard_action(Menu menu) {
    if (IsKeyPressed(KEY_Q)) return UiAction::quit;
    switch (menu) {
    case Menu::title:
        if (IsKeyPressed(KEY_ENTER)) return UiAction::start;
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::quit;
        break;
    case Menu::playing:
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::pause;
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
    case Menu::victory:
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER)) return UiAction::resume;
        if (IsKeyPressed(KEY_R)) return UiAction::restart;
        break;
    case Menu::evolution:
        if (IsKeyPressed(KEY_ONE)) return UiAction::choice1;
        if (IsKeyPressed(KEY_TWO)) return UiAction::choice2;
        if (IsKeyPressed(KEY_THREE)) return UiAction::choice3;
        break;
    }
    return UiAction::none;
}

unsigned number(std::string_view argument, std::string_view name) {
    unsigned value{};
    const auto end = argument.data() + argument.size();
    const auto result = std::from_chars(argument.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end) throw std::invalid_argument("Invalid " + std::string(name));
    return value;
}

struct Options {
    Execution execution{Backend::grid};
    unsigned seed = Simulation::default_seed;
    bool quick = false;
    bool trace = false;
    bool developer = false;
};

void trace_state(const Simulation& run, const char* state) {
    const auto center = run.school_center();
    std::cout << "state=" << state << " tick=" << run.tick() << " population=" << run.population()
              << " level=" << run.level() << " satiety=" << run.satiety() << " x=" << center.x
              << " y=" << center.y << " stamina=" << run.stamina() << std::endl;
}

void trace_hunter(const Simulation& run, Camera2D camera) {
    const auto center = run.school_center();
    const Agent* nearest = nullptr;
    double distance = std::numeric_limits<double>::infinity();
    for (const auto& fish : run.world().agents) {
        if (fish.species != Species::shallow_hunter) continue;
        const auto gap = length_squared(fish.position - center);
        if (gap < distance) {
            nearest = &fish;
            distance = gap;
        }
    }
    if (!nearest) return;
    const auto point = GetWorldToScreen2D({nearest->position.x, nearest->position.y}, camera);
    std::cout << "hunter tick=" << run.tick() << " id=" << nearest->id << " distance=" << std::sqrt(distance)
              << " screen_x=" << point.x << " screen_y=" << point.y << " sated=" << nearest->sated_ticks
              << " population=" << run.population() << " camera_x=" << camera.target.x
              << " camera_y=" << camera.target.y << " zoom=" << camera.zoom << std::endl;
}

void play(const Options& options) {
    GameWindow window;
    GameCanvas canvas;
    SetTargetFPS(60);
    Simulation run(options.seed, options.execution);
    Camera2D camera = initial_camera(run);
    ViewState view;
    view.menu = options.quick ? Menu::playing : Menu::title;
    view.developer_info = options.developer;
    CombatFeedback feedback;
    Menu restart_from = Menu::paused;
    double accumulator = 0;
    if (options.trace) trace_state(run, options.quick ? "start" : "title");

    while (!WindowShouldClose()) {
        const float elapsed = std::clamp(GetFrameTime(), 0.0F, 0.15F);
        const Rectangle viewport = viewport_for_window();
        const Vector2 mouse = GetMousePosition();
        const bool inside = CheckCollisionPointRec(mouse, viewport);
        view.mouse = {(mouse.x - viewport.x) * canvas_width / viewport.width,
                      (mouse.y - viewport.y) * canvas_height / viewport.height};
        if (!inside) view.mouse = {-1, -1};
        if (IsKeyPressed(KEY_F3)) view.developer_info = !view.developer_info;
        if (IsKeyPressed(KEY_F)) view.hitboxes = !view.hitboxes;

        auto action = keyboard_action(view.menu);
        if (!IsWindowFocused() && view.menu == Menu::playing) action = UiAction::pause;
        if (action == UiAction::none && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            const auto controls = layout(view.menu, run);
            if (const auto* selected = controls.hovered(view.mouse)) action = selected->action;
        }
        if (action == UiAction::quit) break;
        switch (action) {
        case UiAction::start:
            view.menu = Menu::playing;
            if (options.trace) trace_state(run, "start");
            break;
        case UiAction::fullscreen: ToggleBorderlessWindowed(); break;
        case UiAction::pause:
            view.menu = Menu::paused;
            if (options.trace) trace_state(run, "paused");
            break;
        case UiAction::resume:
            view.menu = Menu::playing;
            if (options.trace) trace_state(run, "resumed");
            break;
        case UiAction::restart: restart_from = view.menu; view.menu = Menu::restart; break;
        case UiAction::cancel: view.menu = restart_from; break;
        case UiAction::confirm:
            run = Simulation(options.seed, options.execution);
            camera = initial_camera(run);
            feedback = {};
            accumulator = 0;
            view.last_tick_ms.reset();
            view.menu = Menu::playing;
            if (options.trace) trace_state(run, "restart");
            break;
        case UiAction::choice1:
        case UiAction::choice2:
        case UiAction::choice3: {
            const auto choices = run.evolution_options();
            const auto index = static_cast<std::size_t>(action) - static_cast<std::size_t>(UiAction::choice1);
            if (index < choices.size() && run.choose_upgrade(choices[index]) && run.evolution_options().empty()) {
                view.menu = Menu::playing;
            }
            break;
        }
        case UiAction::none:
        case UiAction::quit: break;
        }

        if (view.menu == Menu::playing) {
            PlayerInput input;
            input.sprint = IsKeyDown(KEY_SPACE);
            if (inside && !layout(view.menu, run).hovered(view.mouse)) {
                const auto point = GetScreenToWorld2D(view.mouse, camera);
                input.target = Vec2{point.x, point.y};
            }
            accumulator += elapsed;
            for (unsigned steps = 0; accumulator >= Simulation::step_seconds && steps < 8; ++steps) {
                const bool won = run.won();
                const auto start = view.developer_info ? std::chrono::steady_clock::now()
                                                       : std::chrono::steady_clock::time_point{};
                run.step(input);
                if (view.developer_info) {
                    view.last_tick_ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
                }
                accumulator -= Simulation::step_seconds;
                feedback.record(run);
                if (options.trace) {
                    for (const auto& meal : run.last_meals()) {
                        std::cout << "meal tick=" << run.tick() << " eater=" << meal.eater << " prey="
                                  << meal.prey << " growth=" << meal.growth << std::endl;
                    }
                    for (const auto& bite : run.last_bites()) {
                        if (bite.lethal) {
                            std::cout << "predation tick=" << run.tick() << " hunter=" << bite.attacker
                                      << " prey=" << bite.victim << " population=" << run.population() << std::endl;
                        }
                    }
                    for (const auto& death : run.last_deaths()) {
                        if (death.species == Species::player && death.cause == DeathCause::predation) {
                            std::cout << "player_eaten tick=" << run.tick() << " id=" << death.agent
                                      << " population=" << run.population() << std::endl;
                        }
                    }
                    if (run.tick() % 12 == 0) trace_hunter(run, camera);
                    if (run.tick() % 60 == 0) trace_state(run, "playing");
                }
                if (run.game_over()) view.menu = Menu::extinct;
                else if (!won && run.won()) view.menu = Menu::victory;
                else if (!run.evolution_options().empty()) view.menu = Menu::evolution;
                if (view.menu != Menu::playing) break;
            }
            if (!run.game_over()) follow_school(camera, run, elapsed);
        }
        if (view.menu != Menu::playing) {
            accumulator = 0;
        }
        view.feedback = feedback.entries();
        draw_frame(run, camera, view, canvas.target, viewport);
    }
    if (options.trace) trace_state(run, "exit");
}
}  // namespace

int main(int argc, char** argv) try {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--help") {
            std::cout << "Usage: abyss [--quick-start] [--seed=N] [--trace] [--dev-info]\n"
                         "             [--backend=brute|grid|parallel] [--workers=1..64 (parallel only)]\n";
            return 0;
        }
        if (arg == "--quick-start") options.quick = true;
        else if (arg == "--trace") options.trace = true;
        else if (arg == "--dev-info") options.developer = true;
        else if (arg.starts_with("--seed=")) options.seed = number(arg.substr(7), "seed");
        else if (arg.starts_with("--workers=")) {
            options.execution.workers = number(arg.substr(10), "workers");
            if (options.execution.workers == 0 || options.execution.workers > 64) {
                throw std::invalid_argument("Workers must be in 1..64");
            }
        } else if (arg.starts_with("--backend=")) {
            const auto backend = parse_backend(arg.substr(10));
            if (!backend) throw std::invalid_argument("Unknown backend");
            options.execution.backend = *backend;
        } else {
            throw std::invalid_argument("Unknown argument: " + std::string(arg));
        }
    }
    if (options.execution.workers != 0 && options.execution.backend != Backend::parallel) {
        throw std::invalid_argument("--workers requires --backend=parallel");
    }
    play(options);
    return 0;
} catch (const std::exception& error) {
    std::cerr << "abyss: " << error.what() << '\n';
    return 1;
}
