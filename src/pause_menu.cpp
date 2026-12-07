/**
 * @file pause_menu.cpp
 * @brief Pause screen input handling and drawing.
 */

#include "pause_menu.hpp"

#include <algorithm>
#include "creatures.hpp"

#include <array>
#include <cmath>
#include <cstdio>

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

/// Three short rows listing every wild species by what the school can currently do to it.
void draw_food_chain(const UiFont& font, const Simulation& run, float top, float time) {
    eyebrow(font, "FOOD CHAIN", content_x, top, ui_palette::accent);
    struct Row { const char* label; FoodRelation relation; Color tint; };
    constexpr std::array rows{
        Row{"Swallow", FoodRelation::swallow, ui_palette::mint},
        Row{"Gang up", FoodRelation::swarm, ui_palette::gold},
        Row{"Danger", FoodRelation::danger, ui_palette::ember},
    };
    constexpr float label_width = 72, slot = (content_width - label_width) / 12, row_pitch = 25, icon = 8;
    static_assert(static_cast<int>(Species::count) - 1 == 12, "One slot per wild species");
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const float y = top + 17 + row_pitch * static_cast<float>(i);
        draw_panel({content_x, y, content_width, row_pitch - 2}, ui_palette::inset, Fade(rows[i].tint, .30F));
        font.text(rows[i].label, content_x + 10, y + 4, 14, rows[i].tint);
        float x = content_x + label_width + slot * .5F;
        for (unsigned s = 1; s < static_cast<unsigned>(Species::count); ++s) {
            const auto species = static_cast<Species>(s);
            if (run.relation_to(species) != rows[i].relation) continue;
            DrawCircleV({x, y + (row_pitch - 2) * .5F}, 11, Fade(rows[i].tint, .16F));
            specimen(species, x, y + (row_pitch - 2) * .5F, icon, time, rows[i].tint);
            x += slot;
        }
        if (x == content_x + label_width + slot * .5F) font.text("None", content_x + label_width, y + 5, 12, muted);
    }
}

/// Footer strip of the school panel: a gold label and one line of text.
struct Footer { const char* label; const char* text; Color tint; };

/**
 * @brief The shared right-hand panel of the pause Overview, victory and Game Over cards.
 *
 * A picture of the school (the real player art in a small V formation at the current body size),
 * eight numbers with icons, the traits gained with their cumulative effect, and a footer line.
 * With `food_chain` the traits use two columns and the food chain rows sit above the footer.
 */
void draw_school_panel(const UiFont& font, const Simulation& run, float time, float top, float picture_height,
                       bool ghost, const Footer& footer, bool food_chain = false) {
    const auto& statistics = run.statistics();
    const float left = content_x;
    const auto picture = Rectangle{left, top, content_width, picture_height};
    draw_panel(picture, ui_palette::inset);
    {
        // Formation: leader at the right, followers fan out behind it. Size follows the school's body size.
        const float size = std::clamp(run.body_size() * 0.7F, 9.0F, 20.0F);
        // As many fish as fit the picture's height, so a big school never spills out of the frame.
        const float half = picture.height * .5F;
        const auto fit = static_cast<std::size_t>(std::max(0.0F, std::floor((half - size) / (size * 1.05F))));
        const std::size_t shown = std::clamp<std::size_t>(ghost ? statistics.peak_population : run.population(), 1,
                                                          std::min<std::size_t>(9, 1 + 2 * fit));
        const float cx = picture.x + picture.width * .5F + size * 2.2F;
        const float cy = picture.y + picture.height * .5F;
        BeginScissorMode(static_cast<int>(picture.x) + 1, static_cast<int>(picture.y) + 1,
                         static_cast<int>(picture.width) - 2, static_cast<int>(picture.height) - 2);
        for (std::size_t i = shown; i-- > 0;) {
            const float row = static_cast<float>((i + 1) / 2);
            const float side = i == 0 ? 0.0F : (i % 2 ? -1.0F : 1.0F);
            const float bob = 2.5F * std::sin(time * 1.3F + static_cast<float>(i) * 1.7F);
            const Agent sample{static_cast<AgentId>(900 + i), Species::player,
                               {cx - row * size * 1.9F, cy + side * row * size * 1.05F + bob}, {72, 0}, size};
            draw_creature(sample, time, mint, ghost ? .30F : 1.0F);
        }
        EndScissorMode();
    }

    const float grid = top + picture_height + 14;
    const auto zone = zone_at(run.world().depth_at(run.school_center()));
    const unsigned long long seconds = run.tick() / 60;
    const bool maxed = run.level() >= Simulation::max_level;
    struct Cell { Icon icon; const char* label; std::array<char, 40> value; float size; Color tint; float meter; };
    const auto text = [](const char* format, auto... args) {
        std::array<char, 40> out{};
        std::snprintf(out.data(), out.size(), format, args...);
        return out;
    };
    const float capacity = static_cast<float>(std::max<std::size_t>(1, run.school_capacity()));
    const std::array<Cell, 8> cells{{
        {Icon::fish, "SCHOOL", text("%zu / %zu", run.population(), run.school_capacity()), 20, mint,
         static_cast<float>(run.population()) / capacity},
        {Icon::level, "LEVEL", text("%u / %u", run.level(), Simulation::max_level), 20, ui_palette::accent,
         maxed ? 1.0F : run.growth() / std::max(1.0F, run.growth_needed())},
        {Icon::spread, "BODY SIZE", text("%.0f", run.body_size()), 20, interface_text, -1},
        {zone == Zone::sunlight ? Icon::sun : zone == Zone::twilight ? Icon::twilight : Icon::moon, "ZONE",
         text("%s", zone_parameters(zone).name), 15, interface_text, -1},
        {Icon::bite, "FISH EATEN", text("%llu", static_cast<unsigned long long>(statistics.kills)), 20, interface_text, -1},
        {Icon::flame, "FISH LOST", text("%llu", static_cast<unsigned long long>(statistics.losses)), 20,
         statistics.losses ? ui_palette::ember : interface_text, -1},
        {Icon::breed, "PEAK SCHOOL", text("%zu", statistics.peak_population), 20, interface_text, -1},
        {Icon::clock, "PLAY TIME", text("%llu:%02llu", seconds / 60, seconds % 60), 20, interface_text, -1},
    }};
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const auto& cell = cells[i];
        const float x = left + static_cast<float>(i % 4) * 139;
        const float y = grid + static_cast<float>(i / 4) * 52;
        draw_icon(cell.icon, {x + 9, y + 8}, 8, ui_palette::muted);
        eyebrow(font, cell.label, x + 26, y + 1);
        font.text(cell.value.data(), x + 26, y + 17 + (cell.size < 20 ? 3 : 0), cell.size, cell.tint);
        if (cell.meter >= 0) draw_meter({x + 26, y + 43, 100, 4}, cell.meter, cell.tint);
    }

    const float traits = grid + 112;
    DrawLineEx({left, traits - 6}, {left + content_width, traits - 6}, 1, Fade(muted, .28F));
    eyebrow(font, "TRAITS", left, traits, ui_palette::accent);
    std::array<unsigned, 5> counts{};
    for (const auto upgrade : statistics.upgrades) ++counts[static_cast<std::size_t>(upgrade)];
    float x = left, y = traits + 20;
    bool any = false;
    for (std::size_t i = 0; i < counts.size(); ++i) {
        if (!counts[i]) continue;
        any = true;
        const auto trait = static_cast<Upgrade>(i);
        const float radius = food_chain ? 9.0F : 11.0F;
        DrawCircleV({x + 11, y + 10}, radius, Fade(ui_palette::accent, .13F));
        draw_icon(trait_pictogram(trait), {x + 11, y + 10}, radius * .65F, ui_palette::accent);
        font.text(trait_name(trait), x + 28, y + 2, 15);
        if (counts[i] > 1) {
            font.text(TextFormat("x%u", counts[i]), x + 28 + font.width(trait_name(trait), 15) + 6, y + 4, 12, muted);
        }
        font.text(trait_total(trait, run.effects()).data(), x + (food_chain ? 162 : 230), y + 3, 14, mint);
        if (!food_chain) {
            y += 23;
        } else if (x == left) {
            x += content_width * .5F;
        } else {
            x = left;
            y += 21;
        }
    }
    if (!any) font.text("None yet. Every new level adds one.", left, traits + 22, 14, muted);

    if (food_chain) draw_food_chain(font, run, traits + 88, time);

    draw_panel({left, 494, content_width, 40}, ui_palette::inset);
    eyebrow(font, footer.label, left + 14, 508, footer.tint);
    font.text(footer.text, left + 108, 506, 14);
}

/// Left-column header shared by the pause, victory and Game Over cards.
void draw_card_frame(const UiFont& font, const char* label, const char* title, Color tint, Color rim) {
    draw_panel(panel_bounds, interface_panel, rim);
    eyebrow(font, label, 84, 56, tint);
    font.text(title, 82, 72, 38);
    DrawLineEx({300, 56}, {300, 544}, 1, Fade(muted, .28F));
}

void draw_summary_lines(const UiFont& font, float y, const std::array<std::array<const char*, 2>, 3>& lines) {
    for (std::size_t i = 0; i < lines.size(); ++i) {
        font.text(lines[i][0], 84, y + static_cast<float>(i) * 22, 13, muted);
        font.text(lines[i][1], 168, y - 2 + static_cast<float>(i) * 22, 16);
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
        {"Fullscreen", "Borderless window (F)"},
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
                     Vector2 mouse, bool fullscreen, float time) {
    draw_card_frame(font, "PAUSED", "Paused", mint, ui_palette::edge);
    constexpr std::array<std::array<const char*, 2>, 4> keys{{
        {"Esc", "resume"}, {"R", "restart"}, {"Q", "quit"}, {"Tab", "switch page"},
    }};
    eyebrow(font, "SHORTCUTS", 84, 292, ui_palette::accent);
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const float y = 312 + static_cast<float>(i) * 20;
        font.text(keys[i][0], 84, y, 14);
        font.text(keys[i][1], 134, y, 14, muted);
    }
    constexpr std::array<std::array<const char*, 2>, 5> controls{{
        {"Mouse", "lead the school"}, {"Left click / Space", "sprint"},
        {"Right click / Tab", "spread out"}, {"M", "mute"}, {"F", "fullscreen"},
    }};
    eyebrow(font, "CONTROLS", 84, 410, ui_palette::accent);
    for (std::size_t i = 0; i < controls.size(); ++i) {
        const float y = 430 + static_cast<float>(i) * 20;
        font.text(controls[i][0], 84, y, 13);
        font.text(controls[i][1], 84 + 106, y, 13, muted);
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
    if (state.tab == PauseTab::overview) {
        std::array<char, 96> goal{};  // TextFormat's rotating buffers would be reused by the panel's own text
        if (run.won()) std::snprintf(goal.data(), goal.size(), "Leviathan defeated. Explore freely, or restart for a new run.");
        else if (run.level() < Simulation::max_level) {
            std::snprintf(goal.data(), goal.size(), "Eat to reach level %u, then find the Leviathan below.", Simulation::max_level);
        } else std::snprintf(goal.data(), goal.size(), "Find the Leviathan in the Midnight Zone and defeat it together.");
        draw_school_panel(font, run, time, 100, 86, false, {"NEXT GOAL", goal.data(), ui_palette::gold}, true);
    } else {
        draw_settings(font, state, settings, mouse, fullscreen);
    }
}

void draw_ending_card(const UiFont& font, const Simulation& run, bool victory, float time) {
    const auto seconds = static_cast<unsigned long long>(run.tick() / 60);
    const auto& statistics = run.statistics();
    const Color tint = victory ? mint : ui_palette::ember;
    draw_card_frame(font, victory ? "VICTORY" : "GAME OVER", victory ? "Victory" : "Game Over", tint,
                    victory ? mint : Fade(ui_palette::ember, .8F));
    font.text(victory ? "The Leviathan has fallen." : "Your school has gone extinct.", 84, 118, 16, muted);
    if (victory) {
        draw_summary_lines(font, 152, {{{"Time taken", TextFormat("%llu:%02llu", seconds / 60, seconds % 60)},
                                        {"Final level", TextFormat("%u", run.level())},
                                        {"Survivors", TextFormat("%zu", run.population())}}});
    } else {
        draw_summary_lines(font, 152, {{{"Survived", TextFormat("%llu:%02llu", seconds / 60, seconds % 60)},
                                        {"Reached level", TextFormat("%u", run.level())},
                                        {"Peak school", TextFormat("%zu", statistics.peak_population)}}});
    }
    const char* note = victory ? "Continue to keep exploring the deep, or start a new run."
                               : "The deep keeps its secrets. Dive again and take a new route.";
    draw_school_panel(font, run, time, 60, 150, !victory, {victory ? "WELL DONE" : "NEXT TIME", note, victory ? mint : ui_palette::gold});
}

}  // namespace abyss
