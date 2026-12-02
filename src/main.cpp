#include "abyss/simulation.hpp"
#include "renderer.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <raylib.h>

namespace {

using abyss::Demo;

class GameWindow {
public:
    GameWindow() {
        SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
        InitWindow(abyss::canvas_width, abyss::canvas_height, "Abyss: Evolution");
        SetWindowMinSize(640, 400);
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

class GameCanvas {
public:
    GameCanvas() : target(LoadRenderTexture(abyss::canvas_width, abyss::canvas_height)) {
        if (!IsRenderTextureValid(target)) throw std::runtime_error("Cannot create the game canvas");
        SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
    }
    ~GameCanvas() { UnloadRenderTexture(target); }
    GameCanvas(const GameCanvas&) = delete;
    GameCanvas& operator=(const GameCanvas&) = delete;

    RenderTexture2D target;
};

Rectangle viewport_for_window() noexcept {
    const float width = static_cast<float>(std::max(1, GetScreenWidth()));
    const float height = static_cast<float>(std::max(1, GetScreenHeight()));
    const float scale = std::min(width / abyss::canvas_width, height / abyss::canvas_height);
    const float view_width = abyss::canvas_width * scale;
    const float view_height = abyss::canvas_height * scale;
    return {(width - view_width) * 0.5F, (height - view_height) * 0.5F, view_width, view_height};
}

abyss::Simulation start_run(Demo demo, abyss::Execution execution, std::uint32_t seed) {
    if (demo == Demo::none) {
        return abyss::Simulation(seed, execution);
    }
    using namespace abyss;
    if (demo == Demo::colony || demo == Demo::evolution) {
        World world{{2400, 1800}, {}};
        for (const Vec2 position : std::array{Vec2{620, 590}, Vec2{570, 550},
                                               Vec2{565, 626}, Vec2{650, 642}}) {
            Agent fish{static_cast<AgentId>(world.agents.size() + 1), Species::reef_swimmer,
                       position, {}, 76.0F, 18.0F};
            fish.colony = player_colony;
            world.agents.push_back(fish);
        }
        if (demo == Demo::evolution) {
            // Actual contact on the first tick earns the four points needed for an offer.
            world.food.assign(4, Food{world.agents.front().position});
        }
        for (const Vec2 point : std::array{Vec2{658, 590}, Vec2{702, 600}, Vec2{745, 618},
                                           Vec2{797, 649}, Vec2{858, 695}, Vec2{922, 751}}) {
            world.food.push_back({point});
        }
        return Simulation(std::move(world), Simulation::default_seed, execution);
    }
    if (demo == Demo::school || demo == Demo::danger) {
        World world{{1600, 1100}, {}};
        const bool school = demo == Demo::school;
        Agent leader{1, Species::reef_swimmer, {470, 310}, {}, school ? 10.5F : 62.0F, 14.0F};
        leader.colony = player_colony;
        if (!school) leader.health = 12.0F;
        world.agents.push_back(leader);
        if (school) {
            for (const Vec2 position : std::array{Vec2{493, 310}, Vec2{526, 284}, Vec2{526, 336}}) {
                Agent fish{90 + static_cast<AgentId>(world.agents.size() - 1), Species::schooling_fish,
                           position, {26, 0}, 80.0F, 11.0F};
                fish.colony = schooling_colony;
                world.agents.push_back(fish);
            }
        } else {
            Agent survivor{2, Species::reef_swimmer, {600, 350}, {}, 70.0F, 14.0F};
            survivor.colony = player_colony;
            world.agents.push_back(survivor);
            Agent hunter{90, Species::hunter, {376, 310}, {36, 0}, 75.0F, 22.0F};
            hunter.colony = hunter_colony;
            world.agents.push_back(hunter);
        }
        Simulation simulation(std::move(world), Simulation::default_seed, execution);
        simulation.set_reproduction_enabled(false);
        return simulation;
    }
    if (demo == Demo::combat) {
        World world{{1600, 1100}, {}};
        for (const Vec2 position : std::array{Vec2{405, 367}, Vec2{448, 317}, Vec2{453, 412},
                                               Vec2{478, 348}, Vec2{418, 415}}) {
            Agent fish{static_cast<AgentId>(world.agents.size() + 1), Species::reef_swimmer,
                       position, {}, 88.0F, 15.0F};
            fish.colony = player_colony;
            world.agents.push_back(fish);
        }
        Agent apex{90, Species::apex_predator, {562, 365}, {-30, 9}, 69.0F, 32.0F};
        apex.colony = apex_colony;
        world.agents.push_back(apex);
        Simulation simulation(std::move(world), Simulation::default_seed, execution);
        simulation.set_reproduction_enabled(false);
        return simulation;
    }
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
    Simulation simulation(std::move(world), Simulation::default_seed, execution);
    simulation.set_reproduction_enabled(false);
    return simulation;
}

Camera2D initial_camera(const abyss::Simulation& simulation) {
    const auto position = simulation.leader()->position;
    return {{abyss::canvas_width / 2.0F, abyss::canvas_height / 2.0F}, {position.x, position.y}, 0.0F, 1.0F};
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

abyss::UiAction keyboard_action(abyss::Menu menu, bool demo_mode) {
    using namespace abyss;
    if (IsKeyPressed(KEY_Q)) return UiAction::quit;
    if (demo_mode && IsKeyPressed(KEY_F2)) return UiAction::demo_menu;
    switch (menu) {
    case Menu::title:
        if (IsKeyPressed(KEY_ENTER)) return UiAction::start;
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::quit;
        break;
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
    case Menu::demo_picker:
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::demo_menu;
        break;
    }
    return UiAction::none;
}

}  // namespace

int main(int argc, char** argv) try {
    using namespace abyss;
    Demo demo = Demo::none;
    bool trace = false;
    bool developer_info = false;
    bool quick_start = false;
    bool demo_mode = false;
    std::optional<std::uint32_t> seed;
    std::optional<Backend> backend;
    std::size_t workers = 0;
    constexpr auto usage =
        "Usage: abyss [--quick-start] [--seed=N] [--trace] [--dev-info]\n"
        "             [--backend=brute|grid|parallel] [--workers=1..64 (parallel only)]\n"
        "             [--demo-mode] [--demo=colony|evolution|combat|midnight|danger|extinction|school]\n"
        "Demo mode: F2 opens the scene picker; click a card or use 1-8; Esc goes back.\n";
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument(argv[index]);
        if (argument == "--help" && argc == 2) {
            std::cout << usage;
            return EXIT_SUCCESS;
        } else if (argument == "--trace" && !trace) {
            trace = true;
        } else if (argument == "--dev-info" && !developer_info) {
            developer_info = true;
        } else if (argument == "--quick-start" && !quick_start) {
            quick_start = true;
        } else if (argument == "--demo-mode" && !demo_mode) {
            demo_mode = true;
        } else if (argument.starts_with("--seed=") && !seed) {
            std::uint32_t value{};
            const auto number = argument.substr(7);
            const auto end = number.data() + number.size();
            const auto parsed = std::from_chars(number.data(), end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end) {
                std::cerr << usage;
                return EXIT_FAILURE;
            }
            seed = value;
        } else if (argument.starts_with("--backend=") && !backend) {
            backend = parse_backend(argument.substr(10));
            if (!backend) {
                std::cerr << usage;
                return EXIT_FAILURE;
            }
        } else if (argument.starts_with("--workers=") && workers == 0) {
            const auto number = argument.substr(10);
            const auto end = number.data() + number.size();
            const auto parsed = std::from_chars(number.data(), end, workers);
            if (parsed.ec != std::errc{} || parsed.ptr != end || workers < 1 || workers > 64) {
                std::cerr << usage;
                return EXIT_FAILURE;
            }
        } else if (argument.starts_with("--demo=") && demo == Demo::none) {
            const auto scene = std::ranges::find(demo_scenarios, argument.substr(7), &DemoScenario::name);
            if (scene == demo_scenarios.end() || scene->scene == Demo::none) {
                std::cerr << usage;
                return EXIT_FAILURE;
            }
            demo = scene->scene;
        } else {
            std::cerr << usage;
            return EXIT_FAILURE;
        }
    }
    const Execution execution{backend.value_or(Backend::grid), 128.0F, workers};
    if (workers != 0 && execution.backend != Backend::parallel) {
        std::cerr << usage;
        return EXIT_FAILURE;
    }
    if (trace) std::cout << std::unitbuf;
    const GameWindow window;
    if (!IsWindowReady()) {
        return EXIT_FAILURE;
    }

    const GameCanvas canvas;
    const auto run_seed = seed.value_or(Simulation::default_seed);
    auto simulation = start_run(demo, execution, run_seed);
    bool at_title = demo == Demo::none && !quick_start;
    bool show_demo_picker = demo_mode && at_title;
    CombatFeedback feedback;
    const auto trace_run = [&] {
        const auto& config = simulation.execution();
        if (trace) std::cout << "run backend=" << backend_names[static_cast<std::size_t>(config.backend)]
                              << " workers=" << config.workers << '\n';
        if (trace && demo_mode) {
            const auto cues = std::ranges::count_if(feedback.entries(), [](const Feedback& cue) {
                return cue.cue != Cue::none;
            });
            std::cout << "scene " << demo_scenarios[static_cast<std::size_t>(demo)].name
                      << " tick=" << simulation.tick() << " colony=" << simulation.population()
                      << " points=" << simulation.evolution_points() << " target=" << simulation.attack_target()
                      << " intent=" << static_cast<int>(simulation.colony_intent())
                      << " survival=" << simulation.progress().midnight_ticks << " cues=" << cues << '\n';
        }
    };
    trace_run();
    Camera2D camera = initial_camera(simulation);
    double accumulator = 0.0;
    constexpr int max_steps_per_frame = 8;
    constexpr double step_seconds = abyss::Simulation::step_seconds;
    std::array<bool, 3> introduced{};
    std::optional<abyss::Zone> notice;
    std::uint64_t notice_until = 0;
    Vector2 previous_mouse = GetMousePosition();
    std::optional<Vec2> destination;
    bool cruising = false;
    bool boost_requested = false;
    bool paused = demo == Demo::school;
    bool confirm_restart = false;
    bool hitboxes = false;
    std::optional<double> last_tick_ms;
    bool previously_focused = false;
    bool mouse_regroup = false;
    bool regroup_latched = false;
    bool picking_prey = false;
    std::string message;
    double message_until = 0.0;
    std::uint64_t last_trace = 0;
    Menu last_traced_menu = Menu::playing;
    const auto tell = [&](const char* text) {
        message = text;
        message_until = GetTime() + 2.0;
    };
    const auto current_menu = [&] {
        if (show_demo_picker) return Menu::demo_picker;
        if (at_title) return Menu::title;
        if (simulation.game_over()) return Menu::extinct;
        if (confirm_restart) return Menu::restart;
        if (paused) return Menu::paused;
        return simulation.evolution_options().empty() ? Menu::playing : Menu::evolution;
    };
    const auto load_scene = [&](Demo next) {
        demo = next;
        simulation = start_run(demo, execution, run_seed);
        at_title = show_demo_picker = false;
        feedback = {};
        picking_prey = regroup_latched = mouse_regroup = boost_requested = cruising = false;
        destination.reset();
        accumulator = 0.0;
        last_tick_ms.reset();
        camera = initial_camera(simulation);
        introduced = {};
        notice.reset();
        notice_until = 0;
        paused = demo == Demo::school;
        confirm_restart = false;
        message.clear();
        message_until = 0.0;
        last_trace = 0;
        trace_run();
    };

    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        const bool focused = IsWindowFocused();
        if (!focused && previously_focused && !at_title) {
            paused = true;
            confirm_restart = false;
            simulation.clear_player_commands();
            picking_prey = false;
            regroup_latched = false;
            boost_requested = false;
            accumulator = 0.0;
            tell("Focus lost: paused and hunt cleared");
            if (trace) std::cout << "focus lost tick=" << simulation.tick() << " target=0\n";
        }
        previously_focused = focused;
        const Rectangle viewport = viewport_for_window();
        const Vector2 raw_mouse = GetMousePosition();
        const Vector2 mouse{(raw_mouse.x - viewport.x) * canvas_width / viewport.width,
                            (raw_mouse.y - viewport.y) * canvas_height / viewport.height};
        const bool moved_mouse = !IsWindowResized() &&
            (raw_mouse.x != previous_mouse.x || raw_mouse.y != previous_mouse.y);
        previous_mouse = raw_mouse;
        if (IsWindowResized()) {
            destination.reset();
            cruising = false;
        }
        const Menu menu = current_menu();
        const UiLayout buttons = layout(menu, simulation, picking_prey, regroup_latched || mouse_regroup);
        const Button* hovered_button = buttons.hovered(mouse);
        const auto mouse_in_world = [&] {
            return focused && IsCursorOnScreen() && CheckCollisionPointRec(raw_mouse, viewport) &&
                !over_hud(mouse, developer_info, demo_mode) && !hovered_button &&
                !(simulation.tick() < notice_until && CheckCollisionPointRec(mouse, zone_notice_bounds));
        };
        if (menu != Menu::playing || !focused || !IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            mouse_regroup = false;
        } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && mouse_in_world()) {
            mouse_regroup = true;
            picking_prey = false;
            if (trace) std::cout << "order hold-regroup tick=" << simulation.tick() << '\n';
        }
        const bool clicked = focused && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if (trace && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            std::cout << "click x=" << static_cast<int>(mouse.x) << " y=" << static_cast<int>(mouse.y)
                      << " focused=" << focused << " menu=" << static_cast<int>(menu) << '\n';
        }
        UiAction action = clicked && hovered_button ? hovered_button->action
            : focused ? keyboard_action(menu, demo_mode) : UiAction::none;
        std::optional<Demo> requested_demo;
        if (focused && menu == Menu::demo_picker) {
            if (clicked && hovered_button) {
                requested_demo = hovered_button->scene;
            } else if (action == UiAction::none) {
                for (std::size_t i = 0; i < demo_scenarios.size(); ++i) {
                    if (IsKeyPressed(KEY_ONE + static_cast<int>(i))) {
                        requested_demo = demo_scenarios[i].scene;
                        action = UiAction::demo_load;
                        break;
                    }
                }
            }
        }
        if (picking_prey && action == UiAction::pause && !clicked) action = UiAction::forage;
        if (focused && IsKeyPressed(KEY_F)) {
            hitboxes = !hitboxes;
            if (trace) std::cout << "hitboxes=" << hitboxes << '\n';
        }
        if (focused && IsKeyPressed(KEY_F3)) {
            developer_info = !developer_info;
            last_tick_ms.reset();
            if (trace) std::cout << "developer_info=" << developer_info << '\n';
        }
        switch (action) {
        case UiAction::demo_menu:
            show_demo_picker = !show_demo_picker;
            break;
        case UiAction::demo_load:
            if (requested_demo) load_scene(*requested_demo);
            break;
        case UiAction::forage:
            regroup_latched = picking_prey = false;
            simulation.clear_attack();
            break;
        case UiAction::attack:
            if (!mouse_regroup) {
                regroup_latched = false;
                picking_prey = true;
                simulation.clear_attack();
            }
            break;
        case UiAction::regroup:
            regroup_latched = !regroup_latched;
            picking_prey = false;
            simulation.clear_attack();
            break;
        case UiAction::start:
            at_title = false;
            break;
        case UiAction::fullscreen:
            ToggleBorderlessWindowed();
            break;
        case UiAction::breed:
            simulation.set_reproduction_enabled(!simulation.reproduction_enabled());
            tell(simulation.reproduction_enabled() ? "Breeding enabled" : "Breeding paused");
            break;
        case UiAction::pause:
            picking_prey = false;
            paused = true;
            break;
        case UiAction::resume: paused = false; break;
        case UiAction::restart: confirm_restart = true; break;
        case UiAction::cancel: confirm_restart = false; break;
        case UiAction::confirm:
            load_scene(Demo::none);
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
        if (trace && action != UiAction::none) {
            std::cout << "ui " << static_cast<int>(action) << " tick=" << simulation.tick()
                      << " target=" << simulation.attack_target() << " breeding=" << simulation.reproduction_enabled()
                      << " points=" << simulation.evolution_points() << '\n';
        }
        if (action == UiAction::quit) {
            break;
        }
        const double frame_seconds = GetFrameTime();
        const double elapsed = std::isfinite(frame_seconds)
            ? std::clamp(frame_seconds, 0.0, max_steps_per_frame * step_seconds)
            : 0.0;
        if (menu == Menu::playing && action == UiAction::none && focused) {
            const bool has_mouse = mouse_in_world();
            const bool regroup = regroup_latched || mouse_regroup;
            if (regroup && simulation.attack_target()) {
                simulation.clear_attack();
                tell("Hunt withdrawn");
                if (trace) std::cout << "order withdraw tick=" << simulation.tick() << '\n';
            } else if (regroup && !simulation.regrouping()) {
                tell("Regroup: your colony is returning");
            } else if (clicked && has_mouse && !regroup) {
                const AgentId id = pick_fish(simulation.world(), mouse, camera);
                if (id == 0 && !picking_prey) {
                    if (simulation.attack_target()) tell("Hunt cleared");
                    simulation.clear_attack();
                    if (trace) std::cout << "order clear tick=" << simulation.tick() << '\n';
                } else if (simulation.order_attack(id)) {
                    picking_prey = false;
                    if (trace) std::cout << "order attack target=" << id << " tick=" << simulation.tick()
                                         << " zoom=" << camera.zoom << '\n';
                } else if (id != 0) {
                    const Agent* fish = simulation.find_agent(id);
                    tell(fish && fish->colony == player_colony ? "That fish is in your colony" : "Target out of command range");
                }
            }
            if (!has_mouse) {
                destination.reset();
                cruising = false;
            } else if (moved_mouse || clicked || cruising) {
                const Vector2 aim = GetScreenToWorld2D(mouse, camera);
                destination = Vec2{aim.x, aim.y};
                if (moved_mouse || clicked) {
                    const float cruise_radius = cruising ? 144.0F : 176.0F;
                    cruising = length_squared(*destination - simulation.leader()->position) *
                               camera.zoom * camera.zoom > cruise_radius * cruise_radius;
                }
            }
            boost_requested = has_mouse && (boost_requested || IsKeyPressed(KEY_SPACE));
            accumulator += elapsed;
            for (int steps = 0; steps < max_steps_per_frame && accumulator >= step_seconds && simulation.leader() &&
                                simulation.evolution_options().empty(); ++steps) {
                const AgentId previous_leader = simulation.leader()->id;
                const AgentId previous_target = simulation.attack_target();
                const bool was_boosting = simulation.boosting();
                const bool had_offspring = simulation.progress().reached(Milestone::first_birth);
                const bool had_survived = simulation.progress().reached(Milestone::deep_survival);
                const PlayerInput input{destination.value_or(simulation.leader()->position),
                                        boost_requested, regroup};
                if (developer_info) {
                    const auto start = std::chrono::steady_clock::now();
                    simulation.step(input);
                    last_tick_ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
                } else {
                    simulation.step(input);
                }
                feedback.record(simulation, previous_leader, previous_target);
                if (previous_target != 0 && simulation.attack_target() == 0 && simulation.leader()) {
                    const auto& carcasses = simulation.world().carcasses;
                    const auto dead = std::ranges::find(simulation.last_deaths(), previous_target, &DeathEvent::agent);
                    const bool has_carcass = std::ranges::find(carcasses, previous_target, &Carcass::source) != carcasses.end();
                    tell(has_carcass ? "Prey down. Swim into the remains to share."
                         : dead != simulation.last_deaths().end() ? "Prey died. No edible remains."
                         : "Hunt ended: target out of range.");
                }
                if (trace) {
                    if (!was_boosting && simulation.boosting()) {
                        std::cout << "boost tick=" << simulation.tick() << '\n';
                    }
                    for (const auto& bite : simulation.last_bites()) {
                        std::cout << "bite tick=" << simulation.tick() << " attacker=" << bite.attacker
                                  << " victim=" << bite.victim << " damage=" << bite.damage << '\n';
                    }
                    for (const auto& meal : simulation.last_scavenges()) {
                        std::cout << "meal tick=" << simulation.tick() << " eater=" << meal.eater
                                  << " source=" << meal.source << " energy=" << meal.energy << '\n';
                    }
                    for (const auto& meal : simulation.last_plankton()) {
                        std::cout << "plankton_eat tick=" << simulation.tick() << " eater=" << meal.eater
                                  << " portions=" << meal.portions << " energy=" << meal.energy << '\n';
                    }
                    for (const auto& death : simulation.last_deaths()) {
                        std::cout << "death tick=" << simulation.tick() << " agent=" << death.agent
                                  << " colony=" << death.colony << " cause="
                                  << (death.cause == DeathCause::starvation ? "starvation" : "injuries") << '\n';
                    }
                }
                if (simulation.leader() && simulation.leader()->id != previous_leader) {
                    destination.reset();
                    cruising = false;
                    tell("A surviving member is now leading");
                    if (trace) std::cout << "successor tick=" << simulation.tick() << " leader=" << simulation.leader()->id << '\n';
                }
                if (!had_offspring && simulation.progress().reached(Milestone::first_birth)) {
                    tell("Your colony can forage. Hold right mouse to gather it.");
                }
                if (!had_survived && simulation.progress().reached(Milestone::deep_survival)) {
                    tell("Your colony made it. Keep exploring freely.");
                }
                boost_requested = false;
                accumulator -= step_seconds;
            }
        } else {
            destination.reset();
            cruising = false;
            accumulator = 0.0;
            boost_requested = false;
        }
        if (const auto* leader = simulation.leader(); leader && !at_title) {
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
        if (trace && visible_menu != last_traced_menu) {
            last_traced_menu = visible_menu;
            std::cout << "menu " << static_cast<int>(visible_menu) << " tick=" << simulation.tick()
                      << " survival=" << simulation.progress().midnight_ticks << '\n';
        }
        if (trace && simulation.tick() >= last_trace + 4) {
            last_trace = simulation.tick();
            if (const Agent* known_prey = simulation.find_agent(90); known_prey && demo != Demo::none) {
                const auto point = GetWorldToScreen2D({known_prey->position.x, known_prey->position.y}, camera);
                const auto* leader = simulation.leader();
                std::cout << "prey " << last_trace << ' ' << static_cast<int>(point.x) << ' '
                          << static_cast<int>(point.y) << ' ' << known_prey->health
                          << " pursuing=" << known_prey->bite_target
                          << " mouth_overlap=" << (leader && mouth_overlaps(leader->pose(), known_prey->pose())) << '\n';
            }
            if (demo == Demo::combat) {
                const auto& carcasses = simulation.world().carcasses;
                const auto remains = std::ranges::find(carcasses, 90, &Carcass::source);
                if (remains != carcasses.end()) {
                    const auto point = GetWorldToScreen2D({remains->position.x, remains->position.y}, camera);
                    std::cout << "remains " << last_trace << ' ' << static_cast<int>(point.x) << ' '
                              << static_cast<int>(point.y) << ' ' << remains->energy << '\n';
                }
            }
            if (const Agent* leader = simulation.leader()) {
                std::array<std::size_t, Simulation::player_limit> food_orders{};
                std::size_t distinct_orders = 0;
                for (const Agent& member : simulation.world().agents) {
                    if (member.colony == player_colony && member.food_target &&
                        simulation.world().valid_food_target(*member.food_target)) {
                        const auto end = food_orders.begin() + distinct_orders;
                        if (std::find(food_orders.begin(), end, member.food_target->slot) == end) {
                            food_orders[distinct_orders++] = member.food_target->slot;
                        }
                    }
                }
                if (demo == Demo::none || demo == Demo::colony || demo == Demo::evolution) {
                    std::optional<Vector2> nearest;
                    double distance = 290.0 * 290.0;
                    for (const Food& food : simulation.world().food) {
                        const double squared = length_squared(food.position - leader->position);
                        if (!food.active() || squared >= distance) continue;
                        const auto point = GetWorldToScreen2D({food.position.x, food.position.y}, camera);
                        if (CheckCollisionPointRec(point, {0, 0, canvas_width, canvas_height}) &&
                            !over_hud(point, developer_info, demo_mode) && !buttons.hovered(point) &&
                            !(simulation.tick() < notice_until && CheckCollisionPointRec(point, zone_notice_bounds))) {
                            distance = squared;
                            nearest = point;
                        }
                    }
                    if (nearest) {
                        std::cout << "plankton " << static_cast<int>(nearest->x) << ' ' << static_cast<int>(nearest->y) << '\n';
                    }
                }
                std::cout << "state tick=" << last_trace << " colony=" << simulation.population()
                          << " fed=" << leader->food_eaten << " target=" << simulation.attack_target()
                          << " intent=" << static_cast<int>(simulation.colony_intent())
                          << " survival=" << simulation.progress().midnight_ticks
                          << " leader=" << leader->id << " hp=" << leader->health
                          << " zone=" << static_cast<int>(zone_at(simulation.world().depth_at(leader->position)))
                          << " food_orders=" << distinct_orders
                          << " bite_status=" << static_cast<int>(simulation.hunt_status())
                          << " picking=" << picking_prey << " energy=" << leader->energy << '\n';
            }
        }
        const bool show_hover = visible_menu == Menu::playing && mouse_in_world();
        AgentId hover = show_hover ? pick_fish(simulation.world(), mouse, camera) : 0;
        const Agent* fish = simulation.find_agent(hover);
        const auto point = GetScreenToWorld2D(mouse, camera);
        const Vec2 cursor{point.x, point.y};
        const AgentId remains = show_hover && (!fish || fish->colony == player_colony)
            ? pick_carcass(simulation.world(), cursor) : 0;
        if (remains) hover = 0;
        const bool plankton = show_hover && !fish && !remains && over_plankton(simulation.world(), cursor);
        const bool regroup = mouse_regroup || regroup_latched;
        const bool hand = layout(visible_menu, simulation, picking_prey, regroup).hovered(mouse) ||
            (!regroup && simulation.can_order_attack(hover));
        SetMouseCursor(hand ? MOUSE_CURSOR_POINTING_HAND : picking_prey && show_hover
            ? MOUSE_CURSOR_CROSSHAIR : MOUSE_CURSOR_DEFAULT);
        draw_frame(simulation, camera, {visible_menu, simulation.tick() < notice_until ? notice : std::nullopt,
            hover, GetTime() < message_until ? message.c_str() : nullptr, demo != Demo::none, hitboxes,
            developer_info, last_tick_ms, cruising ? std::nullopt : destination, mouse,
            picking_prey, regroup, remains, plankton, feedback.entries(), demo_mode}, canvas.target,
            viewport_for_window());
    }
} catch (const std::exception& error) {
    std::cerr << "abyss: " << error.what() << '\n';
    return EXIT_FAILURE;
}
