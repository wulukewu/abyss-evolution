/**
 * @file settings.hpp
 * @brief User preferences (volumes, brightness, toggles) and their small key=value file.
 *
 * Presentation-only: nothing here reaches the simulation. The file lives in the per-user
 * configuration directory; a missing or corrupt file simply yields the defaults.
 */

#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace abyss {

/// Player-adjustable presentation preferences. Defaults reproduce the look and sound of the game as shipped.
struct Settings {
    static constexpr float min_brightness = 0.70F;  ///< Darkest allowed exposure factor.
    static constexpr float max_brightness = 1.30F;  ///< Brightest allowed exposure factor.

    float master = 1.0F;       ///< Master volume 0..1, applied to the whole audio bus.
    float music = 1.0F;        ///< Music volume 0..1, on top of the per-track mix.
    float sfx = 1.0F;          ///< Sound-effect volume 0..1, on top of the per-cue volumes.
    bool muted = false;        ///< Mute toggle, independent of the volumes.
    float brightness = 1.0F;   ///< World exposure factor, min_brightness..max_brightness (1 = shipped look).
    bool screen_shake = true;  ///< Whether the render-only hit punch and screen shake play.
    bool hints = true;         ///< Whether onboarding hints appear.
    bool fullscreen = false;   ///< Borderless fullscreen requested.
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const Settings&) const = default;
};

/**
 * @brief Force every field into its valid range (non-finite values become the default).
 * @param settings Value to repair.
 * @return The repaired copy.
 */
[[nodiscard]] Settings clamped(Settings settings) noexcept;

/**
 * @brief Parse key=value text; unknown keys, comments and malformed lines are ignored.
 * @param text File contents.
 * @return Parsed settings, clamped, with defaults for everything missing.
 */
[[nodiscard]] Settings parse_settings(std::string_view text);

/**
 * @brief Render settings as the text of the settings file.
 * @param settings Value to write.
 * @return Text that parse_settings() reads back to the same values (up to float printing precision).
 */
[[nodiscard]] std::string serialize_settings(const Settings& settings);

/**
 * @brief Per-user settings file location.
 *
 * macOS `~/Library/Application Support/AbyssEvolution/settings.ini`, Windows `%APPDATA%\AbyssEvolution\settings.ini`,
 * otherwise `$XDG_CONFIG_HOME` or `~/.config/abyss-evolution/settings.ini`.
 *
 * @return The path, or an empty path when no home directory can be determined.
 */
[[nodiscard]] std::filesystem::path settings_path();

/**
 * @brief Read a settings file; never throws.
 * @param path File to read.
 * @return Its settings, or the defaults when it is missing, unreadable or empty.
 */
[[nodiscard]] Settings load_settings(const std::filesystem::path& path);

/**
 * @brief Write a settings file, creating its directory; never throws.
 * @param path     Destination (an empty path does nothing).
 * @param settings Value to store.
 * @return True when the file was written.
 */
bool save_settings(const std::filesystem::path& path, const Settings& settings);

}  // namespace abyss
