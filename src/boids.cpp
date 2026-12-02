#include "abyss/boids.hpp"

#include <cmath>

namespace abyss {

void find_neighbors_brute_force(std::span<const Agent> agents, const Agent& subject, float radius,
                                 std::vector<std::size_t>& neighbors) {
    find_neighbors(agents, subject, radius, {{}, agents.size()}, neighbors);
}

void find_neighbors(std::span<const Agent> agents, const Agent& subject, float radius, Candidates available,
                    std::vector<std::size_t>& neighbors) {
    neighbors.clear();
    if (!std::isfinite(radius) || radius < 0.0F) {
        return;
    }
    const double radius_squared = static_cast<double>(radius) * radius;
    for (std::size_t i = 0; i < available.count; ++i) {
        const auto index = available[i];
        const Agent& candidate = agents[index];
        const float dx = candidate.position.x - subject.position.x;
        if (std::abs(dx) <= radius && candidate.id != subject.id && candidate.species == subject.species &&
            length_squared(candidate.position - subject.position) <= radius_squared) {
            neighbors.push_back(index);
        }
    }
}

BoidsForces boids_forces(std::span<const Agent> agents, const Agent& subject,
                       std::span<const std::size_t> neighbors, float separation_radius) noexcept {
    if (neighbors.empty()) {
        return {};
    }

    Vec2 away_sum{};
    Vec2 velocity_sum{};
    Vec2 offset_sum{};
    const double separation_squared = static_cast<double>(separation_radius) * separation_radius;
    for (std::size_t index : neighbors) {
        const Agent& other = agents[index];
        const Vec2 offset = other.position - subject.position;
        velocity_sum = velocity_sum + other.velocity;
        offset_sum = offset_sum + offset;

        const double distance_squared = length_squared(offset);
        if (distance_squared < separation_squared) {
            // Coincident agents separate in opposite directions without drawing RNG.
            const Vec2 away = distance_squared == 0.0
                ? Vec2{subject.id < other.id ? -1.0F : 1.0F, 0.0F}
                : normalized(offset) * -1.0F;
            const auto strength = static_cast<float>(1.0 - std::sqrt(distance_squared) / separation_radius);
            away_sum = away_sum + away * strength;
        }
    }
    const float inverse_count = 1.0F / static_cast<float>(neighbors.size());
    return {
        limited(away_sum, 1.0F),
        velocity_sum * inverse_count - subject.velocity,
        offset_sum * inverse_count,
    };
}

}  // namespace abyss
