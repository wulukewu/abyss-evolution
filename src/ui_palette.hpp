/**
 * @file ui_palette.hpp
 * @brief Single source of truth for HUD and menu colours (deep-water panels, off-white text, palette accents).
 *
 * Follows docs/ART_DIRECTION.md: dark translucent panels, a thin cool edge, and accents limited to
 * mint (player / positive), ember (danger), gold (gang-up / highlight) plus one dimmed UI accent.
 */

#pragma once

#include <raylib.h>

namespace abyss::ui_palette {

/// Page background behind menus; also the dim veil colour over the world.
inline constexpr Color ink{4, 10, 15, 255};
/// Default panel fill: near-black deep water at about 78% opacity.
inline constexpr Color panel{6, 16, 24, 200};
/// Slightly lighter inset used for rows nested inside a panel.
inline constexpr Color inset{12, 28, 38, 215};
/// Thin cool edge drawn around every panel.
inline constexpr Color edge{58, 96, 108, 170};
/// Hovered or selected button fill.
inline constexpr Color hover{14, 38, 46, 230};
/// Dim track behind every meter.
inline constexpr Color track{18, 36, 44, 255};
/// Primary text (off-white, never pure white).
inline constexpr Color text{220, 232, 236, 255};
/// Secondary muted teal text.
inline constexpr Color muted{128, 162, 170, 255};
/// Player school / positive emphasis.
inline constexpr Color mint{128, 232, 196, 255};
/// Danger / warnings.
inline constexpr Color ember{236, 96, 82, 255};
/// Gang-up cue and highlights.
inline constexpr Color gold{232, 196, 128, 255};
/// Cool teal used for stamina and spread cues.
inline constexpr Color cool{112, 190, 204, 255};
/// Dimmed UI-only accent (levels, evolution, section eyebrows).
inline constexpr Color accent{156, 150, 208, 255};

}  // namespace abyss::ui_palette
