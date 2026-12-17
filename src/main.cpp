#include "renderer.hpp"
#include "audio.hpp"
#include "hit_feel.hpp"
#include "demo.hpp"
#include "guide.hpp"
#include "pause_menu.hpp"
#include "settings.hpp"
#include "art_texture.hpp"
#include "embedded_assets.hpp"
#ifdef __APPLE__
#include "macos_dock_icon.hpp"
#endif

#include <algorithm>
#include <array>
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

/// Title-bar and taskbar icon from the embedded app icon. macOS has no window icons, so the plain
/// executable sets its Dock icon instead.
void set_window_icon() {
#ifdef __APPLE__
    set_macos_dock_icon(assets::abyss_dock_icon());
#else
    const auto bytes = assets::abyss_window_icon();
    Image icon = LoadImageFromMemory(".png", bytes.data(), static_cast<int>(bytes.size()));
    if (icon.data == nullptr) return;
    SetWindowIcon(icon);
    UnloadImage(icon);
#endif
}

class GameWindow {
public:
    GameWindow() {
        SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
        InitWindow(canvas_width, canvas_height, "Abyss: Evolution");
        set_window_icon();
#ifdef _WIN32
        // A DPI-aware Win32 client and its framebuffer use the same pixels.
        // Undo raylib's initial conversion back to the requested logical size.
        SetMouseScale(1.0F, 1.0F);
        const int width = GetRenderWidth();
        const int height = GetRenderHeight();
        if (GetScreenWidth() != width || GetScreenHeight() != height) {
            // Keep the saved window size in pixels when toggling borderless mode.
            SetWindowSize(width, height);
        }
#endif
        SetWindowMinSize(640, 400);
        SetExitKey(KEY_NULL);
    }
    ~GameWindow() { CloseWindow(); }
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;
};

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
    // On the confirmation itself a second Q means yes.
    if (IsKeyPressed(KEY_Q)) return menu == Menu::quit ? UiAction::exit : UiAction::quit;
    switch (menu) {
    case Menu::title:
        if (IsKeyPressed(KEY_ENTER)) return UiAction::start;
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::quit;
        break;
    case Menu::guide:
    case Menu::credits:
    case Menu::atlas:
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::back;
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
    case Menu::quit:
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) return UiAction::exit;
        if (IsKeyPressed(KEY_ESCAPE)) return UiAction::cancel;
        break;
    case Menu::demo:
        if (IsKeyPressed(KEY_ONE)) return UiAction::demo_opening;
        if (IsKeyPressed(KEY_TWO)) return UiAction::demo_twilight;
        if (IsKeyPressed(KEY_THREE)) return UiAction::demo_evolution;
        if (IsKeyPressed(KEY_FOUR)) return UiAction::demo_leviathan;
        if (IsKeyPressed(KEY_FIVE)) return UiAction::demo_extinction;
        if (IsKeyPressed(KEY_SIX)) return UiAction::demo_status;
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
    bool demo = false;
    bool audio = true;
    bool no_hints = false;   ///< --no-hints turns onboarding hints off for this session.
    bool force_hints = false; ///< --hints keeps them on in --demo-mode (used for captures).
};

void trace_state(const Simulation& run, const char* state, int fps = 0) {
    const auto center = run.school_center();
    std::cout << "state=" << state << " tick=" << run.tick() << " population=" << run.population()
              << " level=" << run.level() << " breeding=" << run.breeding() << " x=" << center.x
              << " y=" << center.y << " stamina=" << run.stamina()
              << " fps=" << fps << " spread=" << run.spread()
              << " combo=" << run.feeding_combo() << " frenzy=" << run.frenzy() << std::endl;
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
    FrameRenderer renderer;
    const UiFont font;
    GameAudio audio(options.audio);
    SetTargetFPS(60);
    // Saved preferences; command-line flags override them for this session without being written back.
    const auto settings_file = settings_path();
    Settings settings = load_settings(settings_file);
    const bool hints_locked = options.no_hints || options.force_hints || options.demo;
    const bool file_hints = settings.hints;
    if (hints_locked) settings.hints = options.force_hints && !options.no_hints;
    if (settings.fullscreen) ToggleBorderlessWindowed();
    Settings persisted = settings;
    if (hints_locked) persisted.hints = file_hints;
    Settings applied{};
    bool applied_once = false;
    const auto trace_settings = [&](const char* tag) {
        if (!options.trace) return;
        std::cout << "settings " << tag << " path=" << settings_file.string() << " master=" << settings.master
                  << " music=" << settings.music << " sfx=" << settings.sfx << " muted=" << settings.muted
                  << " brightness=" << settings.brightness << " shake=" << settings.screen_shake
                  << " hints=" << settings.hints << " fullscreen=" << settings.fullscreen << std::endl;
    };
    trace_settings("loaded");
    Simulation run(options.seed, options.execution);
    Camera2D camera = initial_camera(run);
    ViewState view;
    view.menu = options.quick ? Menu::playing : Menu::title;
    view.developer_info = options.developer || options.demo;
    view.demo = options.demo;
    // After victory more Leviathans rise; boss cues, music and the bar follow the one nearest the school.
    const auto identify_leviathan = [&] {
        const auto center = run.school_center();
        view.leviathan.reset();
        double nearest = 0;
        for (const auto& fish : run.world().agents) {
            if (fish.species != Species::leviathan) continue;
            const double distance = length_squared(fish.position - center);
            if (!view.leviathan || distance < nearest) {
                view.leviathan = fish.id;
                nearest = distance;
            }
        }
    };
    identify_leviathan();
    // Hints guide the first run of a session; labelled demos stay clean unless --hints asks for them.
    Guide guide(settings.hints);
    view.pause.hints_locked = hints_locked;
    CombatFeedback feedback;
    HitFeel hit_feel;
    std::array<AgentFlash, 12> flash_buffer{};
    std::array<AgentFlash, 16> wound_buffer{};
    float hit_hold = 0;
    bool left_used_by_menu = false;
    bool right_used_by_menu = false;
    bool spread_latched = false;
    Menu restart_from = Menu::paused;
    Menu quit_from = Menu::paused;
    Menu demo_from = Menu::title;
    double accumulator = 0;
    if (options.trace) trace_state(run, options.quick ? "start" : "title");

    // A level-up only starts the banner (and the school's pulse); the simulation never stops for it.
    const auto announce_level = [&](unsigned before) {
        const bool chained = view.banner.active() && view.banner.age < LevelBanner::pulse_time;
        view.banner = {chained ? view.banner.from : before, run.level(), 0};
        if (options.trace) trace_state(run, "level_up", view.fps);
    };

    const auto reset_view = [&] {
        view.banner = {};
        guide.rebase();
        identify_leviathan();
        camera = initial_camera(run);
        if (run.game_over()) {
            const auto center = run.world().nursery.value_or(Vec2{});
            camera.target = {center.x, center.y};
        } else {
            follow_school(camera, run, 3);
        }
        feedback = {};
        hit_feel.clear();
        spread_latched = false;
        hit_hold = view.shake = view.loss_flash = view.punch = 0;
        view.stamina_fill = 1;
        accumulator = 0;
        view.last_tick_ms.reset();
        view.mean_tick_ms = 0;
        view.timed_ticks = 0;
        view.menu = run.game_over() ? Menu::extinct : Menu::playing;
    };

    while (!WindowShouldClose()) {
        const float elapsed = std::clamp(GetFrameTime(), 0.0F, 0.15F);
        const auto previous_menu = view.menu;
        const bool left_down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        const bool right_down = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
        // A button that closes a menu remains a menu input until it is released.
        left_used_by_menu = left_down && (left_used_by_menu || previous_menu != Menu::playing);
        right_used_by_menu = right_down && (right_used_by_menu || previous_menu != Menu::playing);
        if (previous_menu == Menu::playing && IsKeyPressed(KEY_TAB)) spread_latched = !spread_latched;
        view.time += elapsed;
        const auto frame = frame_layout(GetRenderWidth(), GetRenderHeight());
#ifdef _WIN32
        const Vector2 screen{static_cast<float>(frame.width), static_cast<float>(frame.height)};
#else
        const Vector2 screen{static_cast<float>(std::max(1, GetScreenWidth())),
                             static_cast<float>(std::max(1, GetScreenHeight()))};
#endif
        const Vector2 mouse = frame.mouse_position(GetMousePosition(), screen);
        const bool inside = CheckCollisionPointRec(mouse, {0, 0, frame.size.x, frame.size.y});
        const bool toggle_scenes = options.demo &&
            (IsKeyPressed(KEY_F2) || (view.menu == Menu::demo && IsKeyPressed(KEY_ESCAPE)));
        if (toggle_scenes) {
            if (view.menu == Menu::demo) {
                view.menu = demo_from;
            } else {
                demo_from = view.menu;
                view.menu = Menu::demo;
            }
            if (options.trace) trace_state(run, view.menu == Menu::demo ? "demo_menu" : "demo_closed");
        }
        const Vector2 origin = frame.menu_origin_for(view.menu, options.demo, run);
        view.mouse = {mouse.x - origin.x, mouse.y - origin.y};
        if (IsKeyPressed(KEY_F3)) {
            // Outside demo mode F3 toggles the developer panel; in demo mode it hides the whole
            // demo overlay (DEMO bar and panel) for clean footage, and the backdoor keys keep working.
            if (options.demo) {
                view.demo_hud = !view.demo_hud;
                if (options.trace) std::cout << "demo_hud=" << view.demo_hud << std::endl;
            } else {
                view.developer_info = !view.developer_info;
            }
        }
        if (options.demo && IsKeyPressed(KEY_F4)) {
            auto execution = run.execution();
            execution.backend = static_cast<Backend>(
                (static_cast<std::size_t>(execution.backend) + 1) % backend_names.size());
            execution.workers = options.execution.workers;
            run.set_execution(execution);
            view.last_tick_ms.reset();
            view.mean_tick_ms = 0;
            view.timed_ticks = 0;
            if (options.trace) {
                std::cout << "backend=" << backend_names[static_cast<std::size_t>(execution.backend)]
                          << " workers=" << run.execution().workers << " tick=" << run.tick() << std::endl;
            }
        }
        // F switches full screen (the same borderless toggle as the menus); H shows collision geometry.
        if (IsKeyPressed(KEY_F)) ToggleBorderlessWindowed();
        if (IsKeyPressed(KEY_H)) view.hitboxes = !view.hitboxes;
        if (options.trace || view.developer_info) view.fps = GetFPS();
        if (IsKeyPressed(KEY_M)) settings.muted = !settings.muted;
        view.fullscreen = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
        settings.fullscreen = view.fullscreen;
        view.audio_status = !audio.available() ? "Unavailable" : audio.muted() ? "Muted" : "On";

        auto action = toggle_scenes ? UiAction::none : keyboard_action(view.menu);
        if (!IsWindowFocused() && view.menu == Menu::playing) action = UiAction::pause;
        if (action == UiAction::none && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            const auto controls = layout(view.menu, run);
            if (const auto* selected = controls.hovered(view.mouse)) action = selected->action;
        }
        if (action == UiAction::exit || (action == UiAction::quit && !run_in_progress(view.menu))) break;
        switch (action) {
        case UiAction::start:
            view.menu = Menu::playing;
            if (options.trace) trace_state(run, "start");
            break;
        case UiAction::fullscreen: ToggleBorderlessWindowed(); break;
        case UiAction::guide: view.menu = Menu::guide; break;
        case UiAction::credits: view.menu = Menu::credits; break;
        case UiAction::atlas: view.menu = Menu::atlas; break;
        case UiAction::back: view.menu = view.menu == Menu::atlas ? Menu::guide : Menu::title; break;
        case UiAction::tab_overview: view.pause.tab = PauseTab::overview; break;
        case UiAction::tab_settings: view.pause.tab = PauseTab::settings; break;
        case UiAction::pause:
            view.menu = Menu::paused;
            view.pause.tab = PauseTab::overview;
            view.pause.dragging = -1;
            if (options.trace) trace_state(run, "paused");
            break;
        case UiAction::resume:
            view.menu = Menu::playing;
            if (options.trace) trace_state(run, "resumed");
            break;
        case UiAction::restart: restart_from = view.menu; view.menu = Menu::restart; break;
        case UiAction::cancel:
            if (view.menu == Menu::quit) {
                view.menu = quit_from;
                if (options.trace) trace_state(run, "quit_cancel");
            } else {
                view.menu = restart_from;
            }
            break;
        case UiAction::confirm:
            run = Simulation(options.seed, run.execution());
            reset_view();
            if (options.trace) trace_state(run, "restart");
            break;
        case UiAction::demo_opening:
        case UiAction::demo_twilight:
        case UiAction::demo_evolution:
        case UiAction::demo_leviathan:
        case UiAction::demo_extinction:
        case UiAction::demo_status: {
            const auto scene = static_cast<DemoScene>(
                static_cast<unsigned>(action) - static_cast<unsigned>(UiAction::demo_opening));
            run = DemoRun::create(scene, options.seed, run.execution());
            reset_view();
            if (options.trace) {
                trace_state(run, demo_scene_names[static_cast<std::size_t>(scene)]);
                std::cout << "demo_digest=" << run.digest() << std::endl;
            }
            break;
        }
        case UiAction::quit:  // only reaches here with a run to lose: ask first
            quit_from = view.menu;
            view.menu = Menu::quit;
            if (options.trace) trace_state(run, "quit_confirm");
            break;
        case UiAction::none:
        case UiAction::exit: break;
        }

        if (previous_menu == Menu::paused && view.menu == Menu::paused) {
            const auto edited = update_pause(view.pause, settings, view.mouse);
            if (edited.fullscreen_toggled) ToggleBorderlessWindowed();
            if (edited.hints_touched) view.pause.hints_locked = false;
            if (edited.slider_released) audio.play(SoundCue::meal);
        }

        if (options.demo && view.menu == Menu::playing && previous_menu == Menu::playing) {
            if (IsKeyPressed(KEY_F6)) {
                DemoRun::add_fish(run);
                if (options.trace) trace_state(run, "demo_fish");
            }
            if (IsKeyPressed(KEY_F7)) {
                DemoRun::change_depth(run);
                camera = initial_camera(run);
                follow_school(camera, run, 3);
                if (options.trace) trace_state(run, "demo_depth");
            }
            if (IsKeyPressed(KEY_F5)) {
                const auto level = run.level();
                DemoRun::grant_growth(run);
                if (run.level() > level) {
                    announce_level(level);
                    audio.play(SoundCue::evolved);
                    if (options.trace) trace_state(run, "demo_growth");
                }
            }
            if (IsKeyPressed(KEY_F1)) view.demo_help = !view.demo_help;
            if (IsKeyPressed(KEY_F8)) {
                const bool was_frenzied = run.frenzied();
                DemoRun::start_frenzy(run);
                if (!was_frenzied && run.frenzied()) audio.play(SoundCue::frenzy_start);
                if (options.trace) trace_state(run, "demo_frenzy");
            }
            if (IsKeyPressed(KEY_F9)) {
                DemoRun::refill_stamina(run);
                if (options.trace) trace_state(run, "demo_stamina");
            }
            if (IsKeyPressed(KEY_F10)) {
                view.demo_speed = view.demo_speed >= 4 ? 1 : view.demo_speed * 2;
                if (options.trace) std::cout << "demo_speed=" << view.demo_speed << std::endl;
            }
            if (IsKeyPressed(KEY_F12)) {
                const bool weakened = DemoRun::weaken_leviathan(run);
                if (weakened) audio.play(SoundCue::leviathan_hit);
                if (options.trace) std::cout << "demo_leviathan=" << (weakened ? "weakened" : "absent") << std::endl;
            }
        }

        if (view.menu == Menu::playing) {
            PlayerInput input;
            input.sprint = IsKeyDown(KEY_SPACE) || (left_down && !left_used_by_menu);
            input.spread = spread_latched || (right_down && !right_used_by_menu);
            if (inside) {
                const auto point = GetScreenToWorld2D(mouse, frame.world_camera(camera));
                input.target = Vec2{point.x, point.y};
            }
            if (view.demo_speed > 1) {
                // Fast-forward runs more fixed steps per frame; cap the backlog so a slow frame cannot snowball.
                accumulator = std::min(accumulator + elapsed * view.demo_speed, 8.0 * Simulation::step_seconds);
            } else {
                accumulator += elapsed;
            }
            for (unsigned steps = 0; accumulator >= Simulation::step_seconds && steps < 8; ++steps) {
                const bool won = run.won();
                const bool sprinting = run.sprinting();
                // The timer decrements before combat; a meal can trigger Frenzy after the bites resolve.
                const bool frenzy_bite = run.frenzy() > 1;
                const bool was_frenzied = run.frenzied();
                const auto level = run.level();
                const auto size = run.body_size();
                if (won) identify_leviathan();
                const auto* boss = view.leviathan ? run.find_agent(*view.leviathan) : nullptr;
                const auto boss_phase = boss ? boss->attack.phase : AttackPhase::idle;
                const auto start = view.developer_info ? std::chrono::steady_clock::now()
                                                       : std::chrono::steady_clock::time_point{};
                run.step(input);
                if (view.developer_info) {
                    view.last_tick_ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
                    ++view.timed_ticks;
                    view.mean_tick_ms += (*view.last_tick_ms - view.mean_tick_ms) /
                                         static_cast<double>(view.timed_ticks);
                }
                accumulator -= Simulation::step_seconds;
                feedback.record(run, size, frenzy_bite);
                const auto hits = hit_feel.observe(run, {size, was_frenzied, boss_phase}, view.leviathan);
                if (hits.team_bite) audio.play(SoundCue::team_bite);
                if (hits.predator_bite) audio.play(SoundCue::predator_bite);
                if (hits.leviathan_hit) audio.play(SoundCue::leviathan_hit);
                if (hits.leviathan_miss || hits.lunge_start) audio.play(SoundCue::leviathan_lunge);
                if (hits.frenzy_end) audio.play(SoundCue::frenzy_end);
                if (hits.frenzy_start) {
                    audio.play(SoundCue::frenzy_start);
                    if (options.trace) trace_state(run, "frenzy", view.fps);
                }
                if (!run.last_meals().empty()) audio.play_combo(run.feeding_combo());
                boss = view.leviathan ? run.find_agent(*view.leviathan) : nullptr;
                if (boss && boss->attack.phase != boss_phase) {
                    if (boss->attack.phase == AttackPhase::windup) audio.play(SoundCue::roar);
                    if (options.trace) {
                        std::cout << "leviathan_tick=" << run.tick()
                                  << " phase=" << static_cast<unsigned>(boss->attack.phase)
                                  << " remaining_ticks=" << boss->attack.ticks
                                  << " appetite=" << boss->attack.prey_remaining << std::endl;
                    }
                }
                if (run.sprinting() && !sprinting) audio.play(SoundCue::sprint);
                if (!run.last_meals().empty()) audio.play(SoundCue::meal);
                if (std::ranges::any_of(run.last_deaths(), [](const DeathEvent& death) {
                    return death.species == Species::player;
                })) audio.play(SoundCue::lost);
                if (run.last_birth()) audio.play(SoundCue::birth);
                if (run.level() > level) {
                    announce_level(level);
                    audio.play(SoundCue::level_up);
                }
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
                        if (death.species == Species::player) {
                            std::cout << "player_eaten tick=" << run.tick() << " id=" << death.agent
                                      << " population=" << run.population() << std::endl;
                        }
                    }
                    if (run.tick() % 12 == 0) trace_hunter(run, frame.world_camera(camera));
                    if (run.tick() % 60 == 0) trace_state(run, "playing", view.fps);
                }
                if (run.game_over()) {
                    view.menu = Menu::extinct;
                    audio.play(SoundCue::extinct);
                } else if (!won && run.won()) {
                    view.menu = Menu::victory;
                    audio.play(SoundCue::victory);
                    if (options.trace) trace_state(run, "victory", view.fps);
                }
                if (view.menu != Menu::playing) break;
            }
            if (!run.game_over()) follow_school(camera, run, elapsed);
        }
        if (view.menu != Menu::playing) {
            accumulator = 0;
        }
        if (!applied_once || !(settings == applied)) {
            applied = settings;
            applied_once = true;
            audio.set_levels(settings.master, settings.music, settings.sfx, settings.muted);
            guide.set_enabled(settings.hints);
        }
        {
            // Save once a change settles (not on every frame of a slider drag).
            auto stored = settings;
            if (view.pause.hints_locked) stored.hints = file_hints;
            stored = clamped(stored);
            if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !(stored == persisted)) {
                save_settings(settings_file, stored);  // a failed write is not retried every frame
                persisted = stored;
                trace_settings("saved");
            }
        }
        view.settings = settings;
        if (view.menu == Menu::playing) view.banner.age = std::min(LevelBanner::duration, view.banner.age + elapsed);
        guide.update(run, elapsed, view.menu == Menu::playing && !view.banner.active());
        view.hint = guide.hint();
        audio.update(run, elapsed);
        if (view.menu != Menu::playing) hit_feel.clear();
        hit_feel.update(elapsed);
        view.punch = hit_feel.punch();
        if (options.trace && view.punch > 0) {
            // Evidence: the render-only offset, next to the steering target which must not change with it.
            const auto pv = punch_view(view.punch, view.time);
            const auto steer = GetScreenToWorld2D(mouse, frame_layout(GetRenderWidth(), GetRenderHeight()).world_camera(camera));
            std::cout << "punch tick=" << run.tick() << " punch=" << view.punch << " dx=" << pv.dx << " dy=" << pv.dy
                      << " zoom=" << pv.zoom << " steer_x=" << steer.x << " steer_y=" << steer.y << std::endl;
        }
        view.flashes = std::span<const AgentFlash>(flash_buffer.data(), hit_feel.active_flashes(flash_buffer));
        view.wounds = std::span<const AgentFlash>(wound_buffer.data(), hit_feel.active_wounds(wound_buffer));
        view.feedback = feedback.entries();
        view.shake = std::max(0.0F, view.shake - 5 * elapsed);
        view.loss_flash = std::max(0.0F, view.loss_flash - 6 * elapsed);
        const auto impact = feedback.take_impact();
        view.hold_picture = view.menu == Menu::playing && previous_menu == Menu::playing &&
                            impact == Impact::none && hit_hold > 0;
        view.capture_impact = view.menu == Menu::playing && impact == Impact::kill;
        hit_hold = std::max(0.0F, hit_hold - elapsed);
        if (impact == Impact::kill) {
            view.shake = std::max(view.shake, .70F);
            hit_hold = .040F;
        } else if (impact == Impact::loss) {
            view.shake = view.loss_flash = 1;
            hit_hold = 0;
        }
        const float stamina = static_cast<float>(run.stamina()) / run.effects().sprint_capacity;
        view.stamina_fill = std::min(stamina, view.stamina_fill + 2.5F * elapsed);
        renderer.draw(font, run, camera, view, frame_layout(GetRenderWidth(), GetRenderHeight()));
    }
    {
        auto stored = clamped(settings);
        if (view.pause.hints_locked) stored.hints = file_hints;
        if (!(stored == persisted)) {
            save_settings(settings_file, stored);
            trace_settings("saved");
        }
    }
    if (options.trace) trace_state(run, "exit");
}
}  // namespace

int main(int argc, char** argv) try {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--help") {
            std::cout << "Usage: abyss [--quick-start] [--demo-mode] [--seed=N] [--trace] [--dev-info] [--no-audio]\n"
                         "             [--no-hints] [--hints] [--vector-art]\n"
                         "             [--backend=brute|grid|parallel] [--workers=1..64 (parallel only)]\n"
                         "       abyss --font-license\n";
            return 0;
        }
        if (arg == "--font-license") {
            const auto bytes = assets::abyss_font_license();
            std::cout.write(reinterpret_cast<const char*>(bytes.data()),
                            static_cast<std::streamsize>(bytes.size()));
            return 0;
        }
        if (arg == "--quick-start") options.quick = true;
        else if (arg == "--demo-mode") options.demo = true;
        else if (arg == "--trace") options.trace = true;
        else if (arg == "--dev-info") options.developer = true;
        else if (arg == "--no-audio") options.audio = false;
        else if (arg == "--no-hints") options.no_hints = true;
        else if (arg == "--hints") options.force_hints = true;
        else if (arg == "--vector-art") set_textured_art(false);  // draw the traced flat-colour art instead of textures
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
