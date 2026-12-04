/**
 * @file execution.hpp
 * @brief Backend selection, tuning knobs and the per-tick profiling record.
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace abyss {

/// Execution backends sharing one observable outcome; `brute` is the sequential
/// reference oracle all others must match tick-for-tick.
///
/// - Backend::brute: no indexing, scans every agent directly.
/// - Backend::grid: uniform-grid broad phase, still single threaded.
/// - Backend::parallel: grid plus a worker pool splitting movement across threads.
enum class Backend { brute, grid, parallel };

/// CLI-facing names of every backend, index-aligned with Backend.
inline constexpr std::array<std::string_view, 3> backend_names{"brute", "grid", "parallel"};

/**
 * @brief Parse a command-line backend name into its enum value.
 *
 * Matching is exact and case-sensitive against backend_names().
 *
 * @param name Text such as `"brute"` or `"parallel"`.
 * @return The matching Backend, or `std::nullopt` for an unknown name.
 */
[[nodiscard]] constexpr std::optional<Backend> parse_backend(std::string_view name) noexcept {
    for (std::size_t i = 0; i < backend_names.size(); ++i) {
        if (backend_names[i] == name) return static_cast<Backend>(i);
    }
    return std::nullopt;
}

/**
 * @brief Tunables chosen once per run and passed to the Simulation constructor.
 *
 * All fields are validated there; a brute backend ignores cell_size and workers.
 */
struct Execution {
    Backend backend = Backend::brute;          ///< Search strategy used for neighbors, threats and contacts.
    float cell_size = 128.0F;                  ///< Grid cell side length in world units (grid/parallel only).
    std::size_t workers = 0;                   ///< Worker threads; 0 lets the Simulation clamp hardware concurrency to 1..8 (parallel only).
    std::size_t population_limit = 6530;       ///< Hard cap on total agents accepted into the world.
};

/// Instrumentation buckets that accumulate elapsed nanoseconds during one tick.
enum class Phase { index, steering, threat, boids, forage, movement, combat, plankton, population, other,
                   dispatch, count };
/// Human-readable names of every phase bucket, aligned with Phase except `count`.
inline constexpr std::array<std::string_view, static_cast<std::size_t>(Phase::count)> phase_names{
    "index", "steering", "threat", "boids", "forage", "movement", "combat", "plankton", "population", "other",
    "dispatch"
};

/**
 * @brief Optional timing record filled in by Simulation::step() when requested.
 *
 * Nanosecond sums are accumulated per phase across all workers; candidate
 * counters track broad-phase work to compare search strategies without clocks.
 */
struct TickProfile {
    std::array<std::uint64_t, phase_names.size()> nanoseconds{}; ///< Elapsed ns summed per Phase bucket.
    std::uint64_t neighbor_candidates = 0; ///< Boid/neighbor candidates examined this tick.
    std::uint64_t threat_candidates = 0;   ///< Predator perception candidates examined this tick.
    std::uint64_t forage_candidates = 0;   ///< Food acquisition candidates examined this tick.
    std::uint64_t contact_candidates = 0;  ///< Mouth-contact candidates checked this tick.
};

}  // namespace abyss
