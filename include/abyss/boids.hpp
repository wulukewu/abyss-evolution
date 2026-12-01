#pragma once

#include "abyss/simulation.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace abyss {

void find_neighbors(std::span<const Agent> agents, const Agent& subject, float radius, Candidates candidates,
                    std::vector<std::size_t>& neighbors);

void find_neighbors_brute_force(std::span<const Agent> agents, const Agent& subject, float radius,
                                std::vector<std::size_t>& neighbors);

struct BoidsForces {
    Vec2 separation;
    Vec2 alignment;
    Vec2 cohesion;
};

[[nodiscard]] BoidsForces boids_forces(std::span<const Agent> agents, const Agent& subject,
                                     std::span<const std::size_t> neighbors,
                                     float separation_radius) noexcept;

}  // namespace abyss
