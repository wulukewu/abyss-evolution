/**
 * @file ui.hpp
 * @brief Menu enumeration, palette, font wrapper and the immediate-mode widget drawing helpers.
 */

#pragma once

#include "abyss/simulation.hpp"
#include "ui_palette.hpp"

#include <raylib.h>

namespace abyss {

/// Logical design width; with canvas_height, the resolution every layout coordinate is authored against.
inline constexpr int canvas_width = 960;
/// Logical design height; see canvas_width.
inline constexpr int canvas_height = 600;
/// Base ink color behind panels and page backgrounds.
inline constexpr Color interface_ink = ui_palette::ink;
/// Default translucent panel fill.
inline constexpr Color interface_panel = ui_palette::panel;
/// Primary readable text tone on dark surfaces.
inline constexpr Color interface_text = ui_palette::text;
/// Dimmed secondary text tone for labels and footnotes.
inline constexpr Color interface_muted = ui_palette::muted;
/// Accent violet used for highlights, rings and evolution theming.
inline constexpr Color interface_violet{186, 163, 255, 255};

/**
 * @brief Layout tokens shared by every screen, in canvas pixels (docs/ART_DIRECTION.md, "UI layout tokens").
 */
namespace ui_metrics {
inline constexpr float margin = 12;          ///< Distance of anchored elements from the window edge.
inline constexpr float stack_gap = 8;        ///< Gap between stacked HUD elements.
inline constexpr float panel_padding = 14;   ///< Inner padding of panels, banners and hints.
inline constexpr float card_padding = 24;    ///< Inner padding of modal cards.
inline constexpr float section_gap = 16;     ///< Gap between sections inside a card.
inline constexpr float radius_card = 14;     ///< Corner radius of cards.
inline constexpr float radius_panel = 10;    ///< Corner radius of panels, banners and hints.
inline constexpr float radius_control = 8;   ///< Corner radius of buttons, chips and rows.
inline constexpr float primary_height = 44;  ///< Height of the one filled primary button.
inline constexpr float secondary_height = 38; ///< Height of every other button.
inline constexpr float button_gap = 10;      ///< Gap between stacked or paired buttons.
inline constexpr float top_row_y = 8;        ///< Top of the HUD row (pause button and status strip).
inline constexpr float top_row_height = 32;  ///< Height of the HUD row and of the demo shortcut bar.
/// First free y below the top HUD row (combo meter, state chips, execution panel).
inline constexpr float below_top_row = top_row_y + top_row_height + stack_gap;
/// Height taken at the bottom of the window by the demo shortcut bar, its margin and the gap above it.
inline constexpr float demo_bar_space = margin + top_row_height + stack_gap;
/// Left, top and width of the pause, victory and Game Over card; its height follows its content
/// (card_floor() in pause_menu.hpp) and the whole card is centred when drawn.
inline constexpr float card_x = 60;
inline constexpr float card_y = 36;                       ///< Card top in card layout coordinates.
inline constexpr float card_width = 840;                  ///< Card width.
inline constexpr float preview_height = 94;               ///< School picture on all three cards.
inline constexpr float side_x = card_x + card_padding;    ///< Left column of the card.
inline constexpr float side_width = 192;                  ///< Width of the left column and its buttons.
inline constexpr float content_x = 320;                   ///< Right column of the card.
inline constexpr float content_width = card_x + card_width - card_padding - content_x; ///< Right column width.

/**
 * @brief Convert a corner radius in pixels to raylib's relative roundness for one rectangle.
 * @param bounds Rectangle that will be drawn.
 * @param radius Wanted corner radius in pixels.
 * @return Roundness in [0, 1] to pass to DrawRectangleRounded.
 */
[[nodiscard]] constexpr float roundness(Rectangle bounds, float radius) noexcept {
    const float shorter = bounds.width < bounds.height ? bounds.width : bounds.height;
    if (shorter <= 0) return 0;
    const float value = 2 * radius / shorter;
    return value > 1 ? 1.0F : value;
}
}  // namespace ui_metrics

/**
 * @brief The interface type scale in canvas pixels; every UiFont size is one of these steps
 *        (docs/ART_DIRECTION.md section 13).
 */
namespace ui_type {
inline constexpr float caption = 12; ///< Spaced labels, footnotes and world edge markers.
inline constexpr float small = 14;   ///< Secondary text: hints' detail, key lists, tables, chips.
inline constexpr float body = 16;    ///< Default reading text, secondary buttons, HUD strip.
inline constexpr float large = 20;   ///< Primary buttons, tabs, statistics values, banners.
inline constexpr float heading = 24; ///< Section titles inside a page.
inline constexpr float title = 38;   ///< Page and card titles.
inline constexpr float display = 92; ///< The game name on the title screen.
}  // namespace ui_type

/**
 * @brief Screen rectangles already taken by interface panels in the current frame.
 *
 * World markers (off-screen arrows and their labels) are placed after the panels and pushed
 * clear of them, then reserve their own space.
 */
class UiZones {
public:
    /**
     * @brief Reserve one rectangle; empty rectangles and overflow beyond the capacity are ignored.
     * @param bounds Area in virtual-viewport coordinates.
     */
    void add(Rectangle bounds) noexcept {
        if (bounds.width > 0 && bounds.height > 0 && count_ < zones_.size()) zones_[count_++] = bounds;
    }
    /**
     * @brief Move an item vertically until it is clear of every reserved rectangle.
     *
     * Zones in the upper half push the item down, zones in the lower half push it up.
     *
     * @param item          Wanted rectangle.
     * @param screen_height Height of the viewport.
     * @return The item, shifted in y only.
     */
    [[nodiscard]] Rectangle clear(Rectangle item, float screen_height) const noexcept;

private:
    std::array<Rectangle, 16> zones_{}; ///< Reserved areas; entries beyond count_ are unused.
    std::size_t count_ = 0;             ///< Number of valid zones.
};

/// Which screen (or transitional state) the presentation layer currently shows.
enum class Menu { playing, paused, extinct, restart, title, victory, guide, credits, atlas, demo,
                  quit };  ///< quit is the "Quit game?" confirmation shown over a run in progress.
/// Intents produced by keyboard/mouse handling; the play loop performs each action.
/// quit asks to leave (confirmed first while a run is in progress); exit leaves without asking.
enum class UiAction { none, pause, resume, restart, confirm, cancel, quit, exit,
                      start, fullscreen, guide, credits, atlas, back,
                      demo_opening, demo_twilight, demo_evolution, demo_leviathan, demo_extinction,
                      demo_status, tab_overview, tab_settings };

/// Simple vector pictograms shared by the HUD, the pause button and the level-up banner.
enum class Icon { fish, level, bolt, sun, twilight, moon, spread, kelp, flame, pause,
                  speed, breed, eye, bite, clock };

/**
 * @brief Draw a flat vector icon from raylib primitives.
 * @param icon  Which pictogram to draw.
 * @param center Icon centre in the current drawing space.
 * @param radius Half-size in pixels (the icon fits roughly inside a square of side 2 x radius).
 * @param color Single fill/stroke colour.
 */
void draw_icon(Icon icon, Vector2 center, float radius, Color color);

/**
 * @brief Plain-language trait name shown in the level-up banner and the pause overview.
 * @param trait Upgrade to describe.
 * @return Static string such as "Faster Swimming".
 */
[[nodiscard]] const char* trait_name(Upgrade trait) noexcept;
/**
 * @brief One short line saying what a trait helps with.
 * @param trait Upgrade to describe.
 * @return Static string shown under the trait name in the level-up banner.
 */
[[nodiscard]] const char* trait_summary(Upgrade trait) noexcept;
/**
 * @brief Pictogram used for a trait.
 * @param trait Upgrade to describe.
 * @return The matching icon.
 */
[[nodiscard]] Icon trait_pictogram(Upgrade trait) noexcept;
/**
 * @brief Cumulative effect of a trait over the run, e.g. "Speed 125%".
 * @param trait Upgrade to describe.
 * @param effects The school's stacked effects (Simulation::effects()).
 * @return Short text with the current stat value.
 */
[[nodiscard]] std::array<char, 40> trait_total(Upgrade trait, const EvolutionEffects& effects);

/**
 * @brief Owner of the two embedded Inter atlases (body and display sizes).
 *
 * Loads both fonts once at construction and releases them in RAII fashion;
 * non-copyable because it owns raylib GPU resources.
 */
class UiFont {
public:
    /** @brief Loads the body and display font atlases from embedded assets. */
    UiFont();
    /** @brief Unloads both atlas fonts. */
    ~UiFont();
    /** @brief Copying is disabled: fonts own GPU-side textures. */
    UiFont(const UiFont&) = delete;
    /** @brief Copy assignment is disabled alongside copy construction. */
    UiFont& operator=(const UiFont&) = delete;
    /**
     * @brief Draw one string in canvas coordinates using the size-matched atlas.
     * @param value   Text to render.
     * @param x       Left edge position on the 960x600 canvas.
     * @param y       Baseline top position on the canvas.
     * @param size    Font pixel size; larger than 32 switches to the display atlas.
     * @param color   Fill tint, defaulting to interface_text.
     * @param spacing Extra glyph spacing in pixels.
     */
    void text(const char* value, float x, float y, float size, Color color = interface_text,
              float spacing = 0.3F) const;
    /**
     * @brief Measure a rendered string's width without drawing.
     * @param value   Text to measure.
     * @param size    Font pixel size selecting the atlas.
     * @param spacing Glyph spacing matching the intended draw call.
     * @return Advance width in pixels under the same measurement as text().
     */
    [[nodiscard]] float width(const char* value, float size, float spacing = 0.3F) const;

private:
    /// Choose body or display atlas according to requested size.
    [[nodiscard]] Font atlas(float size) const noexcept { return size > 32 ? display_ : body_; }
    Font body_{};    ///< Small-size atlas for HUD and buttons.
    Font display_{}; ///< Large-size atlas for titles.
};

/**
 * @brief One clickable region plus the intent clicking yields.
 */
struct Button {
    Rectangle bounds{};         ///< Hit rect in canvas coordinates.
    UiAction action = UiAction::none; ///< Intent triggered when clicked.
    const char* title = "";     ///< Label drawn centred inside (or beside icons).
};

/**
 * @brief The handful of active buttons for the current menu screen.
 */
struct UiLayout {
    std::array<Button, 8> buttons{}; ///< Fixed-capacity button list; entries beyond count are unused.
    std::size_t count = 0;           ///< Number of valid entries in buttons.
    /**
     * @brief First button whose bounds contain the mouse point.
     * @param mouse Mouse position expressed in canvas coordinates.
     * @return Matching button pointer within this layout, or nullptr.
     */
    [[nodiscard]] const Button* hovered(Vector2 mouse) const noexcept;
};

/**
 * @brief Compute the click targets appropriate for the visible menu.
 * @param menu       Screen being displayed.
 * @param simulation Live run (currently unused by every layout).
 * @return Layout holding zero to five positioned buttons.
 */
[[nodiscard]] UiLayout layout(Menu menu, const Simulation& simulation);
/**
 * @brief Whether a menu shares the animated front-page background.
 * @param menu Screen in question.
 * @return True for title, guide, credits and atlas screens.
 */
[[nodiscard]] bool is_front_page(Menu menu) noexcept;
/**
 * @brief Whether leaving from a screen would throw away a run, so quitting must be confirmed.
 * @param menu Screen the quit request comes from.
 * @return True while playing, paused, on the victory card and on the restart confirmation.
 */
[[nodiscard]] bool run_in_progress(Menu menu) noexcept;
/**
 * @brief Rounded-rectangle panel used behind most UI content.
 * @param bounds Area to paint in canvas space.
 * @param fill   Panel colour, default interface_panel.
 * @param rim    Outline colour, defaults to a muted steel blue.
 * @param radius Corner radius in pixels, one of the ui_metrics radius tokens.
 */
void draw_panel(Rectangle bounds, Color fill = interface_panel, Color rim = ui_palette::edge,
                float radius = ui_metrics::radius_panel);
/**
 * @brief Horizontal meter (growth/breeding/stamina bars).
 * @param bounds Track rectangle in canvas space.
 * @param amount Fill fraction clamped into [0, 1].
 * @param color  Fill colour chosen per bar meaning.
 */
void draw_meter(Rectangle bounds, float amount, Color color);
/**
 * @brief Paint the layout's buttons with hover highlighting.
 * @param font    Font bundle used for labels.
 * @param layout  Buttons produced by layout().
 * @param mouse   Canvas-space cursor deciding highlight state.
 */
void draw_buttons(const UiFont& font, const UiLayout& layout, Vector2 mouse);
/**
 * @brief Render shared front-page chrome (gradient sky, drifting specks) then dispatch per-screen art.
 * @param font          Font bundle.
 * @param menu          Which front page variant to compose.
 * @param time          Seconds elapsed this session driving animations.
 * @param audio_status  Short status word shown on the title screen ("On"/"Muted"/"Unavailable").
 * @param bounds        Fullscreen area the background gradient fills.
 */
void draw_front_page(const UiFont& font, Menu menu, float time, const char* audio_status, Rectangle bounds);
/**
 * @brief Draw a small creature portrait as used by menus and the level-up banner.
 * @param species  Which creature to draw, facing right.
 * @param x        Body centre, canvas x.
 * @param y        Body centre, canvas y.
 * @param size     Body size in canvas units.
 * @param time     Seconds driving the swim animation.
 * @param tint     Colour passed to the creature art.
 * @param relation Ring drawn around it; swallow draws none.
 * @param opacity  Overall alpha of the portrait.
 */
void specimen(Species species, float x, float y, float size, float time, Color tint,
              FoodRelation relation = FoodRelation::swallow, float opacity = 1.0F);

/**
 * @brief Presentation state of the non-blocking "food chain update" banner shown after a level-up.
 *
 * Purely visual: the simulation keeps running while it is on screen.
 */
struct LevelBanner {
    static constexpr float duration = 3.5F;   ///< Seconds on screen, including both fades.
    static constexpr float pulse_time = .72F; ///< Seconds of the school's non-pausing growth pulse.
    unsigned from = 1;    ///< School level before the level-up being announced.
    unsigned to = 1;      ///< School level reached.
    float age = duration; ///< Seconds shown so far; at or beyond duration the banner is gone.

    /** @brief Whether the banner is still on screen. @return True until duration has elapsed. */
    [[nodiscard]] bool active() const noexcept { return age < duration; }
    /** @brief Fade level. @return Alpha in [0, 1] with a short fade in and a longer fade out. */
    [[nodiscard]] float alpha() const noexcept;
    /** @brief Growth pulse of the school. @return Value in [0, 1], zero outside the first pulse_time. */
    [[nodiscard]] float pulse() const noexcept;
};

/**
 * @brief Draw the level-up banner: new level, trait gained and the species whose food relation changed.
 * @param font   Font bundle.
 * @param banner Levels being announced and the fade state; nothing is drawn when inactive.
 * @param width  Width of the view the banner is centred in.
 * @param bottom Lowest y the banner may reach.
 * @param time   Seconds driving the creature animation.
 * @return Rectangle the banner covers, or an empty rectangle when nothing was drawn.
 */
Rectangle draw_level_banner(const UiFont& font, const LevelBanner& banner, float width, float bottom, float time);

}  // namespace abyss
