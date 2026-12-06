/**
 * @file pause_menu.cpp
 * @brief Pause screen input handling and drawing.
 */

#include "pause_menu.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace abyss {
namespace {

constexpr Rectangle panel_bounds{60, 36, 840, 528};
constexpr float content_x = 320;
constexpr float content_width = 556;
constexpr float rows_top = 112;
constexpr float row_pitch = 42;
constexpr float row_height = 38;
constexpr float track_left = 520;
constexpr float track_width = 262;

constexpr Color mint = ui_palette::mint;
constexpr Color muted = interface_muted;

Rectangle row_bounds(int row) { return {content_x, rows_top + row_pitch * static_cast<float>(row), content_width, row_height}; }
Rectangle track_bounds(int row) {
    const auto r = row_bounds(row);
    return {track_left, r.y + 16, track_width, 6};
}
Rectangle switch_bounds(int row) {
    const auto r = row_bounds(row);
    return {790, r.y + 8, 46, 22};
}
bool is_slider(int row) { return row <= static_cast<int>(SettingRow::brightness); }

/// Current value of a slider row mapped to 0..1 along its track.
float slider_fraction(const Settings& s, int row) {
    switch (static_cast<SettingRow>(row)) {
    case SettingRow::master: return s.master;
    case SettingRow::music: return s.music;
    case SettingRow::sfx: return s.sfx;
    default: return (s.brightness - Settings::min_brightness) / (Settings::max_brightness - Settings::min_brightness);
    }
}

void set_slider(Settings& s, int row, float fraction) {
    fraction = std::clamp(fraction, 0.0F, 1.0F);
    // Snap to whole percent so the displayed number is exactly what is saved.
    const float percent = std::round(fraction * 100.0F) / 100.0F;
    switch (static_cast<SettingRow>(row)) {
    case SettingRow::master: s.master = percent; break;
    case SettingRow::music: s.music = percent; break;
    case SettingRow::sfx: s.sfx = percent; break;
    default:
        s.brightness = std::round((Settings::min_brightness + percent * (Settings::max_brightness - Settings::min_brightness)) * 100.0F) / 100.0F;
        break;
    }
    s = clamped(s);
}

bool* switch_value(Settings& s, int row) {
    switch (static_cast<SettingRow>(row)) {
    case SettingRow::mute: return &s.muted;
    case SettingRow::shake: return &s.screen_shake;
    case SettingRow::hints: return &s.hints;
    case SettingRow::fullscreen: return &s.fullscreen;
    default: return nullptr;
    }
}

void eyebrow(const UiFont& font, const char* value, float x, float y, Color tint = muted) {
    font.text(value, x, y, 12, tint, 1.55F);
}

void stat(const UiFont& font, float x, float y, const char* label, const char* value, Color tint = interface_text) {
    eyebrow(font, label, x, y);
    font.text(value, x, y + 16, 24, tint);
}

void draw_overview(const UiFont& font, const Simulation& run) {
    const auto& statistics = run.statistics();
    const auto center = run.school_center();
    const float depth = run.world().depth_at(center);
    const auto seconds = static_cast<unsigned long long>(run.tick() / 60);
    constexpr std::array<float, 3> columns{320, 505, 690};

    stat(font, columns[0], 110, "LEVEL", TextFormat("%u / %u", run.level(), Simulation::max_level), ui_palette::accent);
    const bool maxed = run.level() >= Simulation::max_level;
    draw_meter({columns[0], 150, 160, 5}, maxed ? 1.0F : run.growth() / std::max(1.0F, run.growth_needed()), ui_palette::accent);
    font.text(maxed ? "Fully grown" : TextFormat("Growth %.0f%%", 100 * run.growth() / std::max(1.0F, run.growth_needed())),
              columns[0], 160, 12, muted);

    stat(font, columns[1], 110, "SCHOOL", TextFormat("%zu / %zu", run.population(), run.school_capacity()), mint);
    draw_meter({columns[1], 150, 160, 5},
               static_cast<float>(run.population()) / static_cast<float>(std::max<std::size_t>(1, run.school_capacity())), mint);
    font.text(TextFormat("Fish alive / room at level %u", run.level()), columns[1], 160, 12, muted);

    const auto zone = zone_at(depth);
    stat(font, columns[2], 110, "ZONE", zone_parameters(zone).name);
    font.text(TextFormat("Depth %.0f%% of the way down", std::clamp(depth, 0.0F, 1.0F) * 100), columns[2], 150, 12, muted);

    stat(font, columns[0], 192, "PLAY TIME", TextFormat("%llu:%02llu", seconds / 60, seconds % 60));
    stat(font, columns[1], 192, "FISH EATEN", TextFormat("%llu", static_cast<unsigned long long>(statistics.kills)));
    stat(font, columns[2], 192, "FISH LOST", TextFormat("%llu", static_cast<unsigned long long>(statistics.losses)),
         statistics.losses ? ui_palette::ember : interface_text);

    DrawLineEx({content_x, 250}, {content_x + content_width, 250}, 1, Fade(muted, .28F));
    eyebrow(font, "TRAITS", content_x, 262, ui_palette::accent);
    std::array<unsigned, 5> counts{};
    for (const auto upgrade : statistics.upgrades) ++counts[static_cast<std::size_t>(upgrade)];
    float y = 282;
    bool any = false;
    for (std::size_t i = 0; i < counts.size(); ++i) {
        if (!counts[i]) continue;
        any = true;
        const auto trait = static_cast<Upgrade>(i);
        DrawCircleV({content_x + 13, y + 11}, 13, Fade(ui_palette::accent, .13F));
        draw_icon(trait_pictogram(trait), {content_x + 13, y + 11}, 8, ui_palette::accent);
        font.text(trait_name(trait), content_x + 36, y + 2, 16);
        if (counts[i] > 1) {
            font.text(TextFormat("x%u", counts[i]), content_x + 36 + font.width(trait_name(trait), 16) + 8, y + 4, 13, muted);
        }
        font.text(trait_total(trait, run.effects()).data(), content_x + 230, y + 3, 15, mint);
        y += 27;
    }
    if (!any) font.text("None yet. Every new level lets you choose a trait.", content_x, 284, 15, muted);

    draw_panel({content_x, 426, content_width, 40}, ui_palette::inset);
    eyebrow(font, "NEXT GOAL", content_x + 14, 440, ui_palette::gold);
    const char* goal = run.won() ? "Leviathan defeated. Explore freely, or restart for a new run."
        : run.level() < Simulation::max_level ? TextFormat("Eat to reach level %u, then find the Leviathan below.", Simulation::max_level)
        : "Find the Leviathan in the Midnight Zone and defeat it together.";
    font.text(goal, content_x + 100, 438, 14);

    eyebrow(font, "CONTROLS", content_x, 480, ui_palette::accent);
    constexpr std::array<std::array<const char*, 2>, 6> keys{{
        {"Mouse", "lead the school"}, {"Right click / Tab", "spread out"},
        {"Left click / Space", "sprint"}, {"M", "mute"},
        {"Esc", "pause / resume"}, {"F3", "developer info"},
    }};
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const float x = content_x + static_cast<float>(i % 2) * 280;
        const float row = 498 + static_cast<float>(i / 2) * 18;
        font.text(keys[i][0], x, row, 13, interface_text);
        font.text(keys[i][1], x + 134, row, 13, muted);
    }
}

void draw_settings(const UiFont& font, const PauseState& state, const Settings& settings, Vector2 mouse, bool fullscreen) {
    struct Row { const char* label; const char* note; };
    constexpr std::array<Row, setting_row_count> rows{{
        {"Master volume", "Everything you hear"},
        {"Music volume", "Ambient tracks and the boss theme"},
        {"Sound effects", "Bites, meals, roars and chimes"},
        {"Brightness", "Exposure of the sea; 100% is the default"},
        {"Mute", "Silences all audio (M)"},
        {"Screen shake", "Camera punch on bites, losses and lunges"},
        {"Onboarding hints", "Short tips at the bottom of the screen"},
        {"Fullscreen", "Borderless window"},
    }};
    for (int i = 0; i < setting_row_count; ++i) {
        const auto r = row_bounds(i);
        const bool active = state.focus == i;
        draw_panel(r, active ? ui_palette::hover : ui_palette::inset, active ? mint : Fade(ui_palette::edge, .5F));
        font.text(rows[static_cast<std::size_t>(i)].label, r.x + 14, r.y + 4, 16);
        const char* note = rows[static_cast<std::size_t>(i)].note;
        if (i == static_cast<int>(SettingRow::hints) && state.hints_locked) note = "Fixed by a command-line flag this session";
        font.text(note, r.x + 14, r.y + 23, 11, muted);
        if (is_slider(i)) {
            const auto track = track_bounds(i);
            const float fraction = slider_fraction(settings, i);
            const bool dragging = state.dragging == i;
            draw_meter(track, fraction, mint);
            if (i == static_cast<int>(SettingRow::brightness)) {  // tick at 100%
                const float x = track.x + track.width * (1.0F - Settings::min_brightness) / (Settings::max_brightness - Settings::min_brightness);
                DrawLineEx({x, track.y - 4}, {x, track.y + track.height + 4}, 1, Fade(muted, .6F));
            }
            DrawCircleV({track.x + track.width * fraction, track.y + 3}, dragging || active ? 8.0F : 6.5F,
                        dragging ? ui_palette::text : mint);
            const float value = i == static_cast<int>(SettingRow::brightness) ? settings.brightness
                : i == static_cast<int>(SettingRow::master) ? settings.master
                : i == static_cast<int>(SettingRow::music) ? settings.music : settings.sfx;
            const char* text = TextFormat("%.0f%%", value * 100);
            font.text(text, r.x + r.width - 14 - font.width(text, 15), r.y + 9, 15, interface_text);
        } else {
            const bool on = static_cast<SettingRow>(i) == SettingRow::fullscreen ? fullscreen
                : static_cast<SettingRow>(i) == SettingRow::mute ? settings.muted
                : static_cast<SettingRow>(i) == SettingRow::shake ? settings.screen_shake : settings.hints;
            const auto sw = switch_bounds(i);
            DrawRectangleRounded(sw, 1, 8, on ? Fade(mint, .35F) : ui_palette::track);
            DrawRectangleRoundedLinesEx(sw, 1, 8, 1, on ? mint : ui_palette::edge);
            DrawCircleV({on ? sw.x + sw.width - 11 : sw.x + 11, sw.y + 11}, 7, on ? mint : muted);
            font.text(on ? "On" : "Off", 846, r.y + 10, 14, on ? mint : muted);
        }
    }
    (void)mouse;
    font.text("Changes are saved automatically.  Up / Down choose, Left / Right adjust.",
              content_x, rows_top + row_pitch * setting_row_count + 6, 13, muted);
}

}  // namespace

PauseInput update_pause(PauseState& state, Settings& settings, Vector2 mouse) {
    PauseInput result;
    const Settings before = settings;
    if (IsKeyPressed(KEY_TAB)) state.tab = state.tab == PauseTab::overview ? PauseTab::settings : PauseTab::overview;
    if (IsKeyPressed(KEY_ONE)) state.tab = PauseTab::overview;
    if (IsKeyPressed(KEY_TWO)) state.tab = PauseTab::settings;
    if (state.tab != PauseTab::settings) {
        state.dragging = -1;
        state.last_mouse = mouse;
        return result;
    }

    const auto activate = [&](int row) {
        if (bool* value = switch_value(settings, row)) {
            if (row == static_cast<int>(SettingRow::fullscreen)) result.fullscreen_toggled = true;
            else *value = !*value;
            if (row == static_cast<int>(SettingRow::hints)) result.hints_touched = true;
            result.changed = true;
        }
    };

    if (mouse.x != state.last_mouse.x || mouse.y != state.last_mouse.y) {
        for (int i = 0; i < setting_row_count; ++i) {
            if (CheckCollisionPointRec(mouse, row_bounds(i))) state.focus = i;
        }
        state.last_mouse = mouse;
    }
    if (IsKeyPressed(KEY_DOWN)) state.focus = (state.focus + 1) % setting_row_count;
    if (IsKeyPressed(KEY_UP)) state.focus = (state.focus + setting_row_count - 1) % setting_row_count;
    const int step = ((IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT)) ? 1 : 0) -
                     ((IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT)) ? 1 : 0);
    if (step != 0) {
        if (is_slider(state.focus)) {
            const float range = state.focus == static_cast<int>(SettingRow::brightness)
                ? Settings::max_brightness - Settings::min_brightness : 1.0F;
            set_slider(settings, state.focus, slider_fraction(settings, state.focus) + static_cast<float>(step) * 0.05F / range);
            result.slider_released = true;
        } else {
            activate(state.focus);
        }
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) activate(state.focus);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (int i = 0; i < setting_row_count; ++i) {
            if (!CheckCollisionPointRec(mouse, row_bounds(i))) continue;
            state.focus = i;
            if (!is_slider(i)) {
                activate(i);
            } else if (mouse.x >= track_left - 12 && mouse.x <= track_left + track_width + 12) {
                state.dragging = i;
            }
        }
    }
    if (state.dragging >= 0) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            set_slider(settings, state.dragging, (mouse.x - track_left) / track_width);
        } else {
            state.dragging = -1;
            result.slider_released = true;
        }
    }
    result.changed = result.changed || !(settings == before);
    return result;
}

void draw_pause_menu(const UiFont& font, const Simulation& run, const PauseState& state, const Settings& settings,
                     Vector2 mouse, bool fullscreen) {
    draw_panel(panel_bounds);
    eyebrow(font, "PAUSED", 84, 56, mint);
    font.text("Paused", 82, 72, 38);
    DrawLineEx({300, 56}, {300, 544}, 1, Fade(muted, .28F));
    eyebrow(font, "SHORTCUTS", 84, 292, ui_palette::accent);
    constexpr std::array<std::array<const char*, 2>, 4> keys{{
        {"Esc", "resume"}, {"R", "restart"}, {"Q", "quit"}, {"Tab", "switch page"},
    }};
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const float y = 312 + static_cast<float>(i) * 22;
        font.text(keys[i][0], 84, y, 14);
        font.text(keys[i][1], 134, y, 14, muted);
    }

    constexpr std::array<std::pair<const char*, PauseTab>, 2> tabs{{{"Overview", PauseTab::overview}, {"Settings", PauseTab::settings}}};
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        const Rectangle r{320 + static_cast<float>(i) * 126, 56, 118, 34};
        const bool active = state.tab == tabs[i].second;
        const bool hover = CheckCollisionPointRec(mouse, r);
        const Color tint = active ? interface_text : hover ? ui_palette::cool : muted;
        font.text(tabs[i].first, r.x + (r.width - font.width(tabs[i].first, 18)) / 2, r.y + 5, 18, tint);
        if (active) DrawRectangleRec({r.x + 8, r.y + 30, r.width - 16, 2.5F}, mint);
    }
    DrawLineEx({content_x, 92}, {content_x + content_width, 92}, 1, Fade(muted, .28F));
    if (state.tab == PauseTab::overview) draw_overview(font, run);
    else draw_settings(font, state, settings, mouse, fullscreen);
}

}  // namespace abyss
