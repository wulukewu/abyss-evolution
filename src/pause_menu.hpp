/**
 * @file pause_menu.hpp
 * @brief The pause screen: an Overview page with run details and a Settings page with sliders and switches.
 *
 * Resume, Restart, Quit and the two tab headers are ordinary UiLayout buttons (ui.cpp); this module
 * owns the Settings widgets (drag, click, keyboard) and draws the whole panel in menu coordinates.
 */

#pragma once

#include "settings.hpp"
#include "ui.hpp"

#include <raylib.h>

namespace abyss {

/// Pages of the pause menu.
enum class PauseTab { overview, settings };

/// Rows of the Settings page, top to bottom: four sliders, then four switches.
enum class SettingRow { master, music, sfx, brightness, mute, shake, hints, fullscreen };
/// Number of rows on the Settings page.
inline constexpr int setting_row_count = 8;

/// Interaction state of the pause menu (not persisted).
struct PauseState {
    PauseTab tab = PauseTab::overview;  ///< Page being shown.
    int focus = 0;                      ///< Settings row that keyboard input and highlight refer to.
    int dragging = -1;                  ///< Slider row being dragged with the mouse, or -1.
    Vector2 last_mouse{-1, -1};         ///< Previous cursor position, to tell mouse hover from keyboard focus.
    bool hints_locked = false;          ///< A command-line flag fixes the hints setting for this session.
};

/// What one frame of pause-menu input changed.
struct PauseInput {
    bool changed = false;            ///< Any setting changed this frame.
    bool slider_released = false;    ///< A slider drag ended (time to save and play a preview sound).
    bool fullscreen_toggled = false; ///< The Fullscreen switch was used; the caller flips the window mode.
    bool hints_touched = false;      ///< The player used the hints switch (lifts the command-line lock).
};

/**
 * @brief Lowest content y of a pause, victory or Game Over card, in card layout coordinates.
 *
 * The taller of the two columns; the card ends card_padding below it.
 *
 * @param menu paused, victory or extinct.
 * @param run  Run shown on the card (its trait count sets the height).
 * @return Canvas y before the card is centred by FrameLayout::menu_origin_for().
 */
[[nodiscard]] float card_floor(Menu menu, const Simulation& run);

/**
 * @brief Handle keyboard and mouse input on the pause screen.
 * @param state    Interaction state, updated.
 * @param settings Preferences, edited in place.
 * @param mouse    Cursor in menu (960x600) coordinates.
 * @return What changed this frame.
 */
PauseInput update_pause(PauseState& state, Settings& settings, Vector2 mouse);

/**
 * @brief Paint the pause panel (tabs, overview or settings, key hints).
 * @param font      Font bundle.
 * @param run       Run described on the Overview page.
 * @param state     Interaction state.
 * @param settings  Current preferences.
 * @param mouse     Cursor in menu coordinates, for hover highlights.
 * @param fullscreen Whether the window is currently borderless fullscreen (display only).
 * @param time      Session seconds animating the school picture on the Overview page.
 */
void draw_pause_menu(const UiFont& font, const Simulation& run, const PauseState& state,
                     const Settings& settings, Vector2 mouse, bool fullscreen, float time);

/**
 * @brief Paint the victory or Game Over card: title and summary on the left (its buttons come from
 *        UiLayout), the same school status panel as the pause Overview on the right.
 * @param font    Font bundle.
 * @param run     Run being summarised.
 * @param victory True for the victory card, false for the extinction card.
 * @param time    Session seconds animating the school picture.
 */
void draw_ending_card(const UiFont& font, const Simulation& run, bool victory, float time);

}  // namespace abyss
