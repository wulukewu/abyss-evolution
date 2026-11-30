#pragma once

#include "abyss/vec2.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace abyss {

using AgentId = std::uint32_t;

enum class Species { player, schooling_fish };

struct SpeciesParameters {
    float max_speed;
    float max_acceleration;
    float initial_energy;
    float initial_size;
    float cruise_speed = 0.0F;
    float perception_radius = 0.0F;
    float separation_radius = 0.0F;
};

[[nodiscard]] const SpeciesParameters& species_parameters(Species species) noexcept;

struct Agent {
    AgentId id;
    Species species;
    Vec2 position;
    Vec2 velocity;
    float energy;
    float body_size;
    Vec2 facing{1.0F, 0.0F};
    bool operator==(const Agent&) const = default;
};

struct World {
    Vec2 size;
    std::vector<Agent> agents;
    bool operator==(const World&) const = default;
};

class Simulation {
public:
    static constexpr double step_seconds = 1.0 / 60.0;
    static constexpr std::uint32_t default_seed = 20261130u;

    explicit Simulation(std::uint32_t seed = default_seed);
    explicit Simulation(World world);

    void step(std::optional<Vec2> player_target = std::nullopt);
    [[nodiscard]] std::uint64_t tick() const noexcept;
    [[nodiscard]] const World& world() const noexcept;
    [[nodiscard]] const Agent& player() const noexcept;

private:
    World world_;
    std::vector<Agent> next_agents_;
    std::vector<std::size_t> neighbors_;
    std::size_t player_index_ = 0;
    std::uint64_t tick_ = 0;
};

}  // namespace abyss
