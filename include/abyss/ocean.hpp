/**
 * @file ocean.hpp
 * @brief Depth zones of the ocean and the per-zone gameplay parameters they define.
 */

#pragma once

namespace abyss {

/// Vertical depth bands of the world; every fish belongs to one habitat zone.
///
/// - Zone::sunlight: upper quarter, bright starting band with cheap plankton.
/// - Zone::twilight: middle band between 25% and 60% depth, holding kelp forests.
/// - Zone::midnight: deepest band below 60% depth where the Leviathan patrols.
enum class Zone { sunlight, twilight, midnight };

/**
 * @brief Static description of one depth zone.
 *
 * All three entries live in a fixed table inside ocean.cpp; the bounds are
 * fractions of the full ocean height as returned by World::depth_at().
 */
struct ZoneParameters {
    const char* name;        ///< Display name shown in menus and HUD.
    const char* description; ///< One-line goal hint for the zone screen.
    float top;               ///< Fractional depth where this zone begins (inclusive).
    float bottom;            ///< Fractional depth where this zone ends (exclusive).
    float food_breeding;     ///< Breeding bar points granted when plankton is eaten here.
};

/**
 * @brief Look up the static parameters of a zone.
 * @param zone Which band's row to return.
 * @return Reference into an internal constant table; never null.
 */
[[nodiscard]] const ZoneParameters& zone_parameters(Zone zone) noexcept;

/**
 * @brief Map a fractional depth to its enclosing zone.
 * @param depth_fraction Depth as produced by World::depth_at(), clamped comparison bounds apply.
 * @return Sunlight below 0.25, Twilight below 0.60, Midnight at or beyond that.
 */
[[nodiscard]] Zone zone_at(float depth_fraction) noexcept;

}  // namespace abyss
