#pragma once

#include "abyss/execution.hpp"
#include "abyss/geometry.hpp"
#include "abyss/ocean.hpp"
#include "abyss/spatial_grid.hpp"
#include "abyss/vec2.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <vector>

namespace abyss {

class ThreadPool;

using AgentId = std::uint32_t;
using ColonyId = std::uint32_t;
inline constexpr ColonyId player_colony = 1;
inline constexpr ColonyId schooling_colony = 2;
inline constexpr ColonyId hunter_colony = 3;
inline constexpr ColonyId apex_colony = 4;

enum class Species { reef_swimmer, schooling_fish, hunter, apex_predator };
enum class Behavior { wander, forage, hunt, flee, follow, regroup };
enum class ColonyIntent { forage, attack, regroup };
enum class Upgrade { mobility, metabolism, perception, reproduction, defense, depth_adaptation };

struct UpgradeInfo {
    const char* name;
    const char* description;
};

struct EvolutionEffects {
    float speed = 1.0F;
    float acceleration = 1.0F;
    float metabolism = 1.0F;
    float perception = 1.0F;
    float defense = 1.0F;
    float depth_stress = 1.0F;
    float birth_threshold = 86.0F;
    float birth_cost = 36.0F;
    bool operator==(const EvolutionEffects&) const = default;
};

[[nodiscard]] const UpgradeInfo& upgrade_info(Upgrade upgrade) noexcept;

struct SpeciesParameters {
    float max_speed;
    float max_acceleration;
    float initial_energy;
    float initial_size;
    float max_body_size;
    float metabolism_per_second;
    float cruise_speed = 0.0F;
    float perception_radius = 0.0F;
    float separation_radius = 0.0F;
    float preferred_depth = 0.0F;
    float depth_tolerance = 1.0F;
    float depth_resistance = 1.0F;
};

[[nodiscard]] const SpeciesParameters& species_parameters(Species species) noexcept;
[[nodiscard]] float depth_stress(Species species, float depth_fraction) noexcept;

struct FoodTarget {
    std::size_t slot;
    std::uint64_t generation;
    bool operator==(const FoodTarget&) const = default;
};

struct Agent {
    AgentId id;
    Species species;
    Vec2 position;
    Vec2 velocity;
    float energy;
    float body_size;
    Vec2 facing{1.0F, 0.0F};
    std::uint64_t food_eaten = 0;
    ColonyId colony = schooling_colony;
    std::uint32_t birth_cooldown = 0;
    std::uint32_t bite_cooldown = 0;
    Behavior behavior = Behavior::wander;
    float health = -1.0F;
    std::uint32_t recovery_delay = 0;
    std::uint32_t hurt_ticks = 0;
    std::uint32_t bite_ticks = 0;
    AgentId bite_target = 0;
    std::uint32_t retreat_ticks = 0;
    std::uint32_t feed_cooldown = 0;
    std::uint32_t fed_ticks = 0;
    std::optional<FoodTarget> food_target = std::nullopt;
    [[nodiscard]] Pose pose() const noexcept { return {position, facing, body_size}; }
    [[nodiscard]] bool alive() const noexcept { return energy > 0.0F && health > 0.0F; }
    bool operator==(const Agent&) const = default;
};

struct BiteEvent {
    AgentId attacker;
    AgentId victim;
    float damage;
    Vec2 position{};
    bool operator==(const BiteEvent&) const = default;
};

enum class BiteStatus { no_target, unavailable, approach, ready, cooldown, low_energy };

struct ScavengeEvent {
    AgentId eater;
    AgentId source;
    float energy;
    Vec2 position{};
    bool operator==(const ScavengeEvent&) const = default;
};

struct PlanktonEvent {
    AgentId eater;
    float energy;
    std::size_t portions;
    bool operator==(const PlanktonEvent&) const = default;
};

enum class DeathCause { injuries, starvation };
struct DeathEvent {
    AgentId agent;
    ColonyId colony;
    Vec2 position;
    DeathCause cause;
    bool operator==(const DeathEvent&) const = default;
};

[[nodiscard]] float max_health(const Agent& agent) noexcept;
[[nodiscard]] bool can_bite(const Agent& attacker, const Agent& victim) noexcept;

struct Food {
    static constexpr float radius = 4.0F;
    static constexpr float growth_gain = 1.6F;
    static constexpr std::uint32_t respawn_ticks = 240;

    Vec2 position;
    std::uint32_t cooldown_ticks = 0;
    std::uint64_t generation = 1;

    [[nodiscard]] bool active() const noexcept { return cooldown_ticks == 0; }
    bool operator==(const Food&) const = default;
};

struct Carcass {
    static constexpr float max_radius = 15.0F;
    static constexpr float max_share = 14.0F;
    static constexpr std::uint32_t lifetime = 12 * 60;
    AgentId source;
    ColonyId colony;
    Vec2 position;
    float radius;
    float energy;
    std::uint32_t ticks_left = lifetime;
    bool rewarded = false;
    bool operator==(const Carcass&) const = default;
};

[[nodiscard]] bool can_scavenge(const Agent& agent, const Carcass& carcass) noexcept;
enum class ScavengeStatus { unavailable, approach, ready, cooldown, full };
[[nodiscard]] ScavengeStatus scavenge_status(const Agent& agent, const Carcass& carcass) noexcept;

struct World {
    Vec2 size;
    std::vector<Agent> agents;
    std::vector<Food> food{};
    bool replenish_npcs = false;
    std::vector<Carcass> carcasses{};
    [[nodiscard]] float depth_at(Vec2 position) const noexcept { return position.y / size.y; }
    [[nodiscard]] bool valid_food_target(FoodTarget target) const noexcept;
    bool operator==(const World&) const = default;
};

struct PlayerInput {
    std::optional<Vec2> target;
    bool boost = false;
    bool regroup = false;
};

enum class Milestone : unsigned {
    first_birth = 1u << 0,
    established_colony = 1u << 1,
    twilight = 1u << 2,
    first_evolution = 1u << 3,
    midnight = 1u << 4,
    deep_survival = 1u << 5,
};

struct Progress {
    unsigned milestones = 0;
    std::uint32_t midnight_ticks = 0;
    std::optional<Milestone> latest;

    [[nodiscard]] bool reached(Milestone milestone) const noexcept;
    void record(Milestone milestone) noexcept;
    bool operator==(const Progress&) const = default;
};

[[nodiscard]] const char* milestone_name(Milestone milestone) noexcept;

class Simulation {
public:
    static constexpr double step_seconds = 1.0 / 60.0;
    static constexpr std::uint32_t default_seed = 20261130u;
    static constexpr float max_energy = 100.0F;
    static constexpr std::size_t player_limit = 12;
    static constexpr std::size_t world_limit = 100;
    static constexpr std::size_t carcass_limit = 48;
    static constexpr std::uint64_t evolution_cost = 4;
    static constexpr std::size_t survival_population = 3;
    static constexpr float survival_energy = 26.0F;
    static constexpr std::uint32_t survival_ticks = 12 * 60;

    explicit Simulation(std::uint32_t seed = default_seed, Execution execution = {});
    explicit Simulation(World world, std::uint32_t seed = default_seed, Execution execution = {});
    ~Simulation();
    Simulation(Simulation&&) noexcept;
    Simulation& operator=(Simulation&&) noexcept;
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    void step(std::optional<Vec2> player_target = std::nullopt);
    void step(const PlayerInput& input, TickProfile* profile = nullptr);
    [[nodiscard]] const Execution& execution() const noexcept { return execution_; }
    [[nodiscard]] bool same_state(const Simulation& other) const;
    [[nodiscard]] std::uint64_t digest() const;
    [[nodiscard]] std::uint64_t tick() const noexcept;
    [[nodiscard]] const World& world() const noexcept;
    [[nodiscard]] const Agent* leader() const noexcept;
    [[nodiscard]] const Agent* find_agent(AgentId id) const noexcept;
    [[nodiscard]] std::size_t population() const noexcept;
    [[nodiscard]] bool game_over() const noexcept { return leader_id_ == 0; }
    [[nodiscard]] bool reproduction_enabled() const noexcept { return reproduce_; }
    void set_reproduction_enabled(bool enabled) noexcept { reproduce_ = enabled; }
    [[nodiscard]] std::uint64_t evolution_points() const noexcept { return evolution_points_; }
    [[nodiscard]] bool evolution_complete() const noexcept;
    [[nodiscard]] std::span<const Upgrade> evolution_options() const noexcept;
    [[nodiscard]] bool choose_upgrade(Upgrade upgrade) noexcept;
    [[nodiscard]] const EvolutionEffects& effects_for(const Agent& agent) const noexcept;
    [[nodiscard]] bool regrouping() const noexcept { return regroup_; }
    [[nodiscard]] bool boosting() const noexcept { return boost_ticks_ != 0; }
    [[nodiscard]] const Progress& progress() const noexcept { return progress_; }
    [[nodiscard]] const std::vector<BiteEvent>& last_bites() const noexcept { return bites_; }
    [[nodiscard]] const std::vector<ScavengeEvent>& last_scavenges() const noexcept { return scavenges_; }
    [[nodiscard]] const std::vector<PlanktonEvent>& last_plankton() const noexcept { return plankton_; }
    [[nodiscard]] const std::vector<DeathEvent>& last_deaths() const noexcept { return deaths_; }
    [[nodiscard]] AgentId attack_target() const noexcept { return attack_target_; }
    [[nodiscard]] ColonyIntent colony_intent() const noexcept;
    [[nodiscard]] bool order_attack(AgentId target) noexcept;
    [[nodiscard]] bool can_order_attack(AgentId target) const noexcept;
    [[nodiscard]] BiteStatus hunt_status() const noexcept;
    [[nodiscard]] std::uint32_t maximum_bite_cooldown(const Agent& agent) const noexcept;
    void clear_attack() noexcept { attack_target_ = 0; }
    void clear_player_commands() noexcept {
        clear_attack();
        regroup_ = false;
        boost_ticks_ = 0;
    }

private:
    [[nodiscard]] static float resource_search_radius(float resource_radius) noexcept;
    struct WorkerScratch {
        std::vector<std::size_t> neighbors;
        std::vector<std::size_t> candidates;
        TickProfile profile;
    };
    struct FoodAward {
        std::size_t bites = 0;
        float energy = 0.0F;
    };
    void resolve_combat();
    void recover_health() noexcept;
    void update_carcasses(TickProfile* profile);
    void earn_evolution(std::size_t points) noexcept;
    void update_food(TickProfile* profile);
    void update_population();
    void replenish_population();
    void update_leader() noexcept;
    void update_progress() noexcept;

    World world_;
    Execution execution_;
    std::vector<Agent> next_agents_;
    std::vector<std::size_t> neighbors_;
    std::vector<std::size_t> candidates_;
    std::vector<std::size_t> wild_indices_;
    std::vector<WorkerScratch> worker_scratch_;
    std::unique_ptr<ThreadPool> pool_;
    SpatialGrid agents_grid_;
    SpatialGrid food_grid_;
    SpatialGrid carcass_grid_;
    SpatialGrid moved_grid_;
    std::vector<FoodAward> food_awards_;
    std::vector<BiteEvent> bites_;
    std::vector<float> damage_;
    std::vector<unsigned> reservations_;
    std::vector<ScavengeEvent> scavenges_;
    std::vector<PlanktonEvent> plankton_;
    std::vector<DeathEvent> deaths_;
    std::mt19937 respawn_random_;
    AgentId leader_id_ = 0;
    AgentId attack_target_ = 0;
    std::uint64_t next_id_ = 1;
    bool reproduce_ = true;
    bool regroup_ = false;
    std::uint32_t boost_ticks_ = 0;
    std::uint32_t boost_cooldown_ = 0;
    EvolutionEffects colony_effects_;
    std::uint64_t evolution_points_ = 0;
    std::size_t evolution_tier_ = 0;
    Progress progress_;
    std::uint64_t tick_ = 0;
};

}  // namespace abyss
