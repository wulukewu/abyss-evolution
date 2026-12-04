/**
 * @file boids.hpp
 * @brief Same-species neighbor search and Reynolds flocking forces.
 */

#pragma once

#include "abyss/simulation.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace abyss {

/**
 * @brief Collect same-species agents within a radius of the subject.
 *
 * Only candidates already provided by `available` are examined (brute force or
 * pre-filtered grid cells); results keep the ascending original-index order of
 * that input. The subject itself, other species and out-of-radius neighbours
 * are all skipped.
 *
 * @param agents    Full ordered agent list the candidate indices refer into.
 * @param subject   Fish whose neighborhood is requested.
 * @param radius    Search radius in world units; non-finite or negative yields nothing.
 * @param candidates Pre-selected index range to scan (see spatial_grid.hpp).
 * @param neighbors Output vector cleared then filled with qualifying original indices.
 */
void find_neighbors(std::span<const Agent> agents, const Agent& subject, float radius, Candidates candidates,
                    std::vector<std::size_t>& neighbors);

/**
 * @brief Convenience wrapper running the full agent list through find_neighbors().
 *
 * Equivalent to calling find_neighbors() with an identity Candidates range.
 *
 * @param agents    Full ordered agent list.
 * @param subject   Fish whose neighborhood is requested.
 * @param radius    Search radius in world units.
 * @param neighbors Output vector cleared then filled with qualifying original indices.
 */
void find_neighbors_brute_force(std::span<const Agent> agents, const Agent& subject, float radius,
                                std::vector<std::size_t>& neighbors);

/**
 * @brief Steering inputs returned for one fish: separation, alignment and cohesion vectors.
 *
 * All three are velocity-space quantities ready to be scaled and summed by steering code.
 */
struct BoidsForces {
    Vec2 separation; ///< Push away from nearby crowding, magnitude at most 1.
    Vec2 alignment;  ///< Average neighbour velocity minus the subject's own velocity.
    Vec2 cohesion;   ///< Mean offset toward neighbours, i.e. direction to their centroid relative to the subject.
};

/**
 * @brief Evaluate the three classic flocking behaviours against pre-found neighbors.
 *
 * Separation only counts neighbours inside separation_radius, falls back to a
 * deterministic side push for coincident pairs (no RNG draw), and is clamped to
 * length 1 so crowded schools stay stable. Alignment compares mean neighbour
 * velocity to the subject's; cohesion points toward the neighbourhood centroid.
 *
 * @param agents            Full ordered agent list.
 * @param subject           Fish being steered.
 * @param neighbors         Indices produced by find_neighbors() for this subject.
 * @param separation_radius Distance below which neighbours repel instead of align.
 * @return The three forces; zero-valued when no neighbours exist.
 */
[[nodiscard]] BoidsForces boids_forces(std::span<const Agent> agents, const Agent& subject,
                                     std::span<const std::size_t> neighbors,
                                     float separation_radius) noexcept;

}  // namespace abyss
