#pragma once

#include "abyss/execution.hpp"
#include "abyss/geometry.hpp"
#include "abyss/ocean.hpp"
#include "abyss/spatial_grid.hpp"

#include <array>
#include <memory>
#include <random>

namespace abyss {

class ThreadPool;
using AgentId = std::uint32_t;

enum class Species { player, shoal, shrimp, puffer, shallow_hunter, lanternfish, jellyfish,
                     squid, barracuda, angler, gulper, octopus, leviathan, count };
enum class Diet { peaceful, hunter, ambusher, stinger, pouncer };
enum class Schooling { none, shoal, swarm };
enum class FoodRelation { swallow, swarm, danger };
enum class Motion { cruise, hunting_player, fleeing };
enum class AttackPhase { idle, windup, lunge, recovery };
enum class Upgrade { swift_fins, fertile, glow_eyes, tight_school, burst };

struct UpgradeInfo {
    const char* name;
    const char* description;
};

struct EvolutionEffects {
    float speed = 1.0F;
    float breeding_gain = 1.0F;
    float perception = 1.0F;
    float counter_damage = 1.0F;
    unsigned sprint_capacity = 300;
    bool operator==(const EvolutionEffects&) const = default;
};

struct SpeciesParameters {
    const char* name;
    float size;
    float speed;
    float acceleration;
    float perception;
    float preferred_depth;
    Zone habitat;
    Diet diet;
    std::size_t minimum;
    std::size_t maximum;
    Schooling schooling = Schooling::none;
};

[[nodiscard]] const UpgradeInfo& upgrade_info(Upgrade upgrade) noexcept;
[[nodiscard]] const SpeciesParameters& species_parameters(Species species) noexcept;
[[nodiscard]] FoodRelation food_relation(float attacker_size, float victim_size) noexcept;

struct PredatorTuning {
    float speed_multiplier;
    unsigned windup_ticks;
    unsigned pack_limit;
};

[[nodiscard]] PredatorTuning predator_tuning(Zone zone) noexcept;
[[nodiscard]] unsigned lunge_appetite(Species species, float size, float school_size) noexcept;

struct Attack {
    AttackPhase phase = AttackPhase::idle;
    unsigned ticks = 0;
    Vec2 heading{};
    unsigned prey_remaining = 0;
    bool operator==(const Attack&) const = default;
};

struct Agent {
    static constexpr unsigned inflation_duration = 180;
    static constexpr unsigned inflation_cooldown = 360;
    static constexpr unsigned ink_cooldown = 420;
    static constexpr unsigned camouflage_cooldown = 360;
    static constexpr unsigned sting_cooldown = 180;
    static constexpr unsigned paralysis_duration = 180;

    AgentId id;
    Species species;
    Vec2 position;
    Vec2 velocity{};
    float body_size = 14.0F;
    Vec2 facing{1.0F, 0.0F};
    std::optional<float> wild_health{};
    AgentId pursuit = 0;
    float patrol_depth = -1.0F;
    unsigned sated_ticks = 0;
    Vec2 meal_position{};
    Motion motion = Motion::cruise;
    std::optional<std::size_t> hotspot{};
    Attack attack{};
    AgentId pack_leader = 0;
    unsigned flank = 0;
    unsigned trait_ticks = 0;  // Species-specific active/recovery timer.
    unsigned paralysis_ticks = 0;
    bool camouflaged = false;

    [[nodiscard]] bool player() const noexcept { return species == Species::player; }
    [[nodiscard]] bool inflated() const noexcept {
        return species == Species::puffer && trait_ticks > inflation_cooldown;
    }
    [[nodiscard]] float size() const noexcept { return inflated() ? body_size * 1.8F : body_size; }
    [[nodiscard]] Pose pose() const noexcept { return {position, facing, size()}; }
    bool operator==(const Agent&) const = default;
};

[[nodiscard]] Vec2 angler_lure(const Agent& angler) noexcept;

struct BiteEvent {
    AgentId attacker;
    AgentId victim;
    float damage;
    Vec2 position;
    bool lethal;
    bool operator==(const BiteEvent&) const = default;
};

struct MealEvent {
    AgentId eater;
    AgentId prey;  // Zero for plankton.
    Vec2 position;
    float breeding;
    float growth;
    bool operator==(const MealEvent&) const = default;
};

struct DeathEvent {
    AgentId agent;
    Species species;
    Vec2 position;
    bool operator==(const DeathEvent&) const = default;
};

struct Food {
    static constexpr float radius = 4.0F;
    static constexpr unsigned respawn_ticks = 7 * 60;
    static constexpr unsigned scrap_duration = 8 * 60;
    Vec2 position;
    unsigned cooldown_ticks = 0;
    std::optional<std::size_t> hotspot{};
    bool scraps = false;
    unsigned lifetime = 0;
    unsigned portions = 0;
    [[nodiscard]] bool active() const noexcept {
        return scraps ? lifetime != 0 && portions != 0 : cooldown_ticks == 0;
    }
    bool operator==(const Food&) const = default;
};

struct Hotspot {
    static constexpr unsigned full_abundance = 75 * 60;
    static constexpr unsigned harvest_cost = 450;
    Vec2 center;
    float radius;
    Zone zone;
    unsigned abundance = full_abundance;
    [[nodiscard]] float richness() const noexcept { return static_cast<float>(abundance) / full_abundance; }
    bool operator==(const Hotspot&) const = default;
};

struct InkCloud {
    static constexpr float radius = 120.0F;
    static constexpr unsigned duration = 240;
    Vec2 center;
    unsigned ticks = duration;
    bool operator==(const InkCloud&) const = default;
};

struct World {
    Vec2 size;
    std::vector<Agent> agents;
    std::vector<Food> food{};
    bool replenish_npcs = false;
    float breeding = 0.0F;
    std::optional<Vec2> nursery;
    std::vector<Hotspot> hotspots{};
    std::vector<InkCloud> ink{};
    [[nodiscard]] float depth_at(Vec2 position) const noexcept { return position.y / size.y; }
    bool operator==(const World&) const = default;
};

struct PlayerInput {
    std::optional<Vec2> target;
    bool sprint = false;
    bool spread = false;
};

enum class Milestone : unsigned {
    first_birth = 1u << 0, twilight = 1u << 1, first_evolution = 1u << 2,
    midnight = 1u << 3, first_swarm = 1u << 4, victory = 1u << 5,
};

struct Progress {
    unsigned milestones = 0;
    std::optional<Milestone> latest;
    [[nodiscard]] bool reached(Milestone milestone) const noexcept;
    void record(Milestone milestone) noexcept;
    bool operator==(const Progress&) const = default;
};

[[nodiscard]] const char* milestone_name(Milestone milestone) noexcept;

/** @brief Cumulative outcomes for one simulation, including play after victory. */
struct RunStatistics {
    std::size_t peak_population = 0;
    std::uint64_t losses = 0;
    std::uint64_t kills = 0;
    std::vector<Upgrade> upgrades;
    bool operator==(const RunStatistics&) const = default;
};

class Simulation {
public:
    static constexpr double step_seconds = 1.0 / 60.0;
    static constexpr std::uint32_t default_seed = 20261130u;
    static constexpr float breeding_goal = 50.0F;
    static constexpr std::size_t player_limit = 30;
    static constexpr std::size_t world_limit = 6530;
    static constexpr unsigned replenishment_interval = 180;
    static constexpr unsigned predator_rest = 180;
    static constexpr unsigned lunge_ticks = 24;
    static constexpr unsigned lunge_recovery = 36;
    /** @brief Number of ticks in the Leviathan's one-second warning. */
    static constexpr unsigned leviathan_windup = 60;
    /** @brief Number of recovery ticks after a Leviathan lunge takes no fish. */
    static constexpr unsigned leviathan_miss_recovery = 72;
    /** @brief Maximum fish the Leviathan can take in one lunge. */
    static constexpr unsigned leviathan_appetite = 6;
    static constexpr unsigned nursery_ticks = 12 * 60;
    static constexpr float nursery_radius = 620.0F;
    static constexpr float nursery_refuge_radius = 240.0F;
    static constexpr unsigned max_level = 7;
    static constexpr unsigned sprint_restart = 36;
    static constexpr unsigned combo_window = 120;
    static constexpr unsigned spread_transition = 24;

    explicit Simulation(std::uint32_t seed = default_seed, Execution execution = {});
    explicit Simulation(World world, std::uint32_t seed = default_seed, Execution execution = {});
    ~Simulation();
    Simulation(Simulation&&) noexcept;
    Simulation& operator=(Simulation&&) noexcept;
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    void step(const PlayerInput& input = {}, TickProfile* profile = nullptr);
    /** @brief Replace execution resources between ticks without changing committed state.
     * @param execution Backend, grid size and workers; population limit must remain unchanged.
     */
    void set_execution(Execution execution);
    [[nodiscard]] const Execution& execution() const noexcept { return execution_; }
    [[nodiscard]] bool same_state(const Simulation& other) const;
    [[nodiscard]] std::uint64_t digest() const;
    [[nodiscard]] std::uint64_t tick() const noexcept { return tick_; }
    [[nodiscard]] const World& world() const noexcept { return world_; }
    [[nodiscard]] const Agent* find_agent(AgentId id) const noexcept;
    [[nodiscard]] std::size_t population() const noexcept { return population_; }
    [[nodiscard]] Vec2 school_center() const noexcept;
    [[nodiscard]] bool game_over() const noexcept { return population_ == 0; }
    [[nodiscard]] bool won() const noexcept { return progress_.reached(Milestone::victory); }
    [[nodiscard]] bool sprinting() const noexcept { return sprint_active_; }
    [[nodiscard]] float spread() const noexcept { return static_cast<float>(spread_ticks_) / spread_transition; }
    [[nodiscard]] float forage_radius() const noexcept { return 66.0F * effects_.perception * (1 + .6F * spread()); }
    [[nodiscard]] bool kelp_at(Vec2 center) const noexcept;
    [[nodiscard]] unsigned stamina() const noexcept { return stamina_; }
    [[nodiscard]] float breeding() const noexcept { return world_.breeding; }
    [[nodiscard]] float growth() const noexcept { return growth_; }
    [[nodiscard]] unsigned feeding_combo() const noexcept { return feeding_combo_; }
    [[nodiscard]] float growth_multiplier() const noexcept;
    [[nodiscard]] unsigned level() const noexcept { return level_; }
    [[nodiscard]] float body_size() const noexcept { return body_size_; }
    [[nodiscard]] float growth_needed() const noexcept;
    [[nodiscard]] FoodRelation relation_to(Species species) const noexcept;
    [[nodiscard]] bool newly_edible(Species species) const noexcept;
    [[nodiscard]] std::span<const Upgrade> evolution_options() const noexcept;
    [[nodiscard]] bool choose_upgrade(Upgrade upgrade);
    [[nodiscard]] const EvolutionEffects& effects() const noexcept { return effects_; }
    [[nodiscard]] const Progress& progress() const noexcept { return progress_; }
    /** @brief Read cumulative statistics; tick() and level() supply the current time and level.
     * @return Statistics for this run.
     */
    [[nodiscard]] const RunStatistics& statistics() const noexcept { return statistics_; }
    [[nodiscard]] const std::vector<BiteEvent>& last_bites() const noexcept { return bites_; }
    [[nodiscard]] const std::vector<MealEvent>& last_meals() const noexcept { return meals_; }
    [[nodiscard]] const std::vector<DeathEvent>& last_deaths() const noexcept { return deaths_; }
    [[nodiscard]] std::optional<AgentId> last_birth() const noexcept { return birth_; }

private:
    friend class DemoRun;

    struct HuntOrder {
        const Agent* leader = nullptr;
        const Agent* target = nullptr;
        unsigned flank = 0;
    };
    struct WorkerScratch {
        std::vector<std::size_t> candidates;
        std::vector<std::size_t> neighbors;
        std::vector<std::uint8_t> broad_mask;
        TickProfile profile;
    };
    [[nodiscard]] Agent move_agent(const Agent& agent, Vec2 target, Vec2 formation, HuntOrder order,
                                   std::optional<std::size_t>& scrap_claim, WorkerScratch& scratch,
                                   TickProfile* profile) const;
    void plan_hunts();
    void index_ink();
    void update_species();
    [[nodiscard]] bool visible_to(const Agent& target, Vec2 observer) const;
    [[nodiscard]] bool in_nursery_refuge(Vec2 position) const noexcept;
    void resolve_combat(TickProfile* profile);
    void update_food(TickProfile* profile);
    void eat(AgentId eater, AgentId prey, Vec2 position, float size, float breeding);
    void update_population();
    void replenish_population();
    void update_evolution();
    void update_progress() noexcept;
    [[nodiscard]] Vec2 sample_in(Zone zone);
    [[nodiscard]] Vec2 sample_hotspot(std::size_t hotspot, float radius_fraction = 1.0F);
    [[nodiscard]] std::optional<std::size_t> spawn_hotspot(Species species, std::size_t ordinal) const noexcept;
    [[nodiscard]] Vec2 sample_spawn(Species species, std::optional<std::size_t> hotspot);
    void add_wild(Species species, Vec2 position, float direction, std::optional<std::size_t> hotspot = {});

    World world_;
    Execution execution_;
    std::vector<Agent> next_agents_;
    std::vector<std::size_t> player_indices_;
    std::vector<std::size_t> pack_hunters_;
    std::vector<HuntOrder> hunt_orders_;
    std::vector<std::size_t> scrap_slots_;
    std::vector<std::optional<std::size_t>> scrap_claims_;
    std::vector<bool> shrimp_feeding_;
    std::vector<std::size_t> ink_cover_;
    bool school_paralyzed_ = false;
    bool school_in_kelp_ = false;
    bool entered_kelp_ = false;
    std::vector<float> brute_x_;
    std::vector<float> brute_y_;
    WorkerScratch scratch_;
    std::vector<WorkerScratch> worker_scratch_;
    std::unique_ptr<ThreadPool> pool_;
    SpatialGrid agents_grid_;
    SpatialGrid food_grid_;
    float max_size_ = 0.0F;
    std::vector<float> damage_;
    std::vector<AgentId> kill_credit_;
    std::vector<BiteEvent> bites_;
    std::vector<MealEvent> meals_;
    std::vector<DeathEvent> deaths_;
    std::optional<AgentId> birth_;
    std::mt19937 random_;
    std::uint64_t next_id_ = 1;
    std::size_t population_ = 0;
    unsigned stamina_ = 300;
    bool sprint_active_ = false;
    bool sprint_held_ = false;
    unsigned spread_ticks_ = 0;
    float body_size_ = 14.0F;
    float growth_ = 0.0F;
    unsigned feeding_combo_ = 0;
    std::uint64_t last_meal_tick_ = 0;
    unsigned level_ = 1;
    EvolutionEffects effects_;
    std::array<Upgrade, 3> offer_{};
    bool choosing_ = false;
    Progress progress_;
    RunStatistics statistics_;
    std::uint64_t tick_ = 0;
};

}  // namespace abyss
