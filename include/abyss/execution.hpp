#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace abyss {

enum class Backend { brute, grid, parallel };
inline constexpr std::array<std::string_view, 3> backend_names{"brute", "grid", "parallel"};
[[nodiscard]] constexpr std::optional<Backend> parse_backend(std::string_view name) noexcept {
    for (std::size_t i = 0; i < backend_names.size(); ++i) {
        if (backend_names[i] == name) return static_cast<Backend>(i);
    }
    return std::nullopt;
}

struct Execution {
    Backend backend = Backend::brute;
    float cell_size = 128.0F;
    std::size_t workers = 0;
    // Larger limits are explicit benchmark configurations; the game uses 100.
    std::size_t population_limit = 100;
};

enum class Phase { index, steering, threat, boids, forage, movement, combat, plankton, carcass, population, other,
                   dispatch, count };
inline constexpr std::array<std::string_view, static_cast<std::size_t>(Phase::count)> phase_names{
    "index", "steering", "threat", "boids", "forage", "movement", "combat", "plankton", "carcass", "population", "other",
    "dispatch"
};

struct TickProfile {
    std::array<std::uint64_t, phase_names.size()> nanoseconds{};
    std::uint64_t neighbor_candidates = 0;
    std::uint64_t threat_candidates = 0;
    std::uint64_t forage_candidates = 0;
    std::uint64_t contact_candidates = 0;
};

}  // namespace abyss
