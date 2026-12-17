/**
 * @file simulation.hpp
 * @brief Fixed-timestep ocean simulation and its public state and controls.
 *
 * Public model of the whole game: species, agents, world objects and the Simulation stepping engine.
 */
#pragma once

#include "abyss/execution.hpp"
#include "abyss/geometry.hpp"
#include "abyss/ocean.hpp"
#include "abyss/spatial_grid.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <random>

/**
 * @brief Everything in Abyss: Evolution: the simulation core (abyss_core) and the desktop game.
 *
 * The headers in include/abyss/ form the graphics-free simulation library; the headers in src/
 * hold the raylib renderer, interface, audio and art used by the game executable.
 */
namespace abyss {

class ThreadPool;
using AgentId = std::uint32_t; ///< Identity assigned from 1 upward in creation order; 0 means "no agent" (e.g. plankton prey).

/// Playable school plus every wild species; table-driven stats live in SpeciesParameters.
enum class Species { player, shoal, shrimp, puffer, shallow_hunter, lanternfish, jellyfish,
                     squid, barracuda, angler, gulper, octopus, leviathan, count };
/// High-level behaviour archetype controlling how a predator approaches the school.
enum class Diet { peaceful, hunter, ambusher, stinger, pouncer };
/// Grouping tendency of peaceful fish, driving formation spacing rules.
enum class Schooling { none, shoal, swarm };
/// Predator-prey verdict derived purely from relative body sizes.
enum class FoodRelation { swallow, swarm, danger };
/// Per-agent steering mode selected by AI each tick.
enum class Motion { cruise, hunting_player, fleeing };
/// Telegraphed attack lifecycle: windup telegraphs, lunge executes, recovery rests.
enum class AttackPhase { idle, windup, lunge, recovery };
/// The five stackable traits; each level above the first grants one fixed trait (trait_for_level()).
enum class Upgrade { swift_fins, fertile, glow_eyes, tight_school, burst };

/**
 * @brief Static text for one upgrade trait.
 */
struct UpgradeInfo {
    const char* name;        ///< Short title of the trait.
    const char* description; ///< One-line effect summary shown under the title.
};

/**
 * @brief Multiplicative stat modifiers accumulated by the traits gained so far.
 *
 * Starts at identity values and stacks on every level-up; breeding_goal and
 * other absolute scales are never touched here.
 */
struct EvolutionEffects {
    float speed = 1.0F;                 ///< Movement speed multiplier.
    float breeding_gain = 1.0F;         ///< Breeding bar fill multiplier.
    float perception = 1.0F;            ///< Forage/perception radius multiplier.
    float counter_damage = 1.0F;        ///< Damage multiplier when biting larger predators.
    unsigned sprint_capacity = 300;     ///< Maximum stamina in ticks regenerated while not sprinting.
    float feed_gain = 1.0F;             ///< Stamina recovery multiplier granted by every meal.
    unsigned frenzy_bonus = 0;          ///< Extra Frenzy duration in ticks added when Frenzy begins.
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const EvolutionEffects&) const = default;
};

/**
 * @brief Static balance table row describing one species.
 *
 * Sizes are world units used directly by food_relation() thresholds; speeds are
 * in units per second consumed by steering; population bounds are enforced by
 * wild replenishment.
 */
struct SpeciesParameters {
    const char* name;          ///< Display name shown in HUD/atlas.
    float size;                ///< Reference body size in world units.
    float speed;               ///< Cruise speed magnitude in world units per second.
    float acceleration;        ///< Steering force budget per second squared.
    float perception;          ///< Detection/engagement radius in world units.
    float preferred_depth;     ///< Fraction of ocean depth this species prefers to hover around.
    Zone habitat;              ///< Depth band it spawns and replenishes in.
    Diet diet;                 ///< Behaviour archetype for its hunts.
    std::size_t minimum;       ///< Replenishment keeps at least this many alive (0 for player/boss).
    std::size_t maximum;       ///< Replenishment caps growth at this many.
    Schooling schooling = Schooling::none; ///< Optional group spacing applied to peaceful species.
};

/**
 * @brief Static text of an upgrade.
 * @param upgrade Which trait to look up.
 * @return Reference into an internal constant table; never null.
 */
[[nodiscard]] const UpgradeInfo& upgrade_info(Upgrade upgrade) noexcept;

/**
 * @brief Body size every school member has at a given level.
 * @param level Level starting at 1; values outside [1, Simulation::max_level] are clamped.
 * @return World-unit size compared against species sizes by food_relation().
 */
[[nodiscard]] float school_body_size(unsigned level) noexcept;

/**
 * @brief The fixed trait applied automatically on reaching a level.
 *
 * Order for levels 2 to 7: swift_fins, fertile, glow_eyes, tight_school, burst, tight_school.
 *
 * @param level Level being reached.
 * @return The trait, or empty for level 1 and for levels above Simulation::max_level.
 */
[[nodiscard]] std::optional<Upgrade> trait_for_level(unsigned level) noexcept;

/**
 * @brief Static balance row for a species.
 * @param species Which species to look up (`Species::count` is not valid here).
 * @return Reference into the immutable species table used by simulation and UI alike.
 */
[[nodiscard]] const SpeciesParameters& species_parameters(Species species) noexcept;

/**
 * @brief Classify the combat stance between two fish purely from their sizes.
 *
 * Thresholds: prey at or under 80% of attacker size can be swallowed whole,
 * over that up to 160% must be gang-bitten, and from 160% up the school's bites
 * only land as rare long shots (see long_shot_chance()). The same three buckets
 * drive HUD rings and AI aggression.
 *
 * @param attacker_size Body size of the biting side.
 * @param victim_size   Body size of the receiving side.
 * @return swallow, swarm or danger verdict.
 */
[[nodiscard]] FoodRelation food_relation(float attacker_size, float victim_size) noexcept;

/**
 * @brief Chance that one school fish's bite on a danger-sized fish actually lands.
 *
 * Every touching school fish rolls once per tick. The chance is 4% at exactly
 * 160% and falls with the square of the size ratio (about 2.6% at 200%, 1.1% at
 * 300%, 0.4% at 500%), so a big school can wear a red-ring fish down while its
 * lunges cost many fish. A landed bite deals normal swarm damage. Long shots on
 * the Leviathan also share its leviathan_bite_slots, so before the final level a
 * head-on charge takes only about 5% (level 5) to 10% (level 6) of its health a
 * minute while costing roughly 90 fish a minute: visible, never worth it.
 *
 * @param attacker_size Body size of the biting school fish.
 * @param victim_size   Body size of the fish being bitten.
 * @return Probability in [0, 1]; 0 unless food_relation() says danger.
 */
[[nodiscard]] float long_shot_chance(float attacker_size, float victim_size) noexcept;

/**
 * @brief Full hit points of a wild fish: Simulation::leviathan_health for the Leviathan, otherwise
 * 0.85 x body size.
 *
 * Wild fish never heal or change size after spawning, so this is also the denominator
 * for health bars.
 *
 * @param species   Species of the fish.
 * @param body_size Body size of the fish.
 * @return Hit points a fresh fish of that species and size starts with.
 */
[[nodiscard]] float wild_health_capacity(Species species, float body_size) noexcept;

/**
 * @brief Zone-scaled hunt tuning applied while predators engage the school.
 */
struct PredatorTuning {
    float speed_multiplier; ///< Engage-phase speed multiplier over cruise speed.
    unsigned windup_ticks;  ///< Telegraph duration before the lunge commits.
    unsigned pack_limit;    ///< Maximum simultaneous flankers allowed in one coordinated hunt.
};

/**
 * @brief Hunt tuning constants for a depth zone.
 *
 * Deeper zones hunt faster with shorter telegraphs (and equal-or-larger packs).
 *
 * @param zone Habitat whose values are requested.
 * @return A copy of the fixed tuning triple for that band.
 */
[[nodiscard]] PredatorTuning predator_tuning(Zone zone) noexcept;

/**
 * @brief How many school members a successful lunge may eat.
 *
 * Bosses always claim six; smaller fish take one unless they dwarf the school,
 * whereupon larger mouths swallow three (under 2.5x ratio) or four.
 *
 * @param species     Attacker species.
 * @param size        Attacker body size.
 * @param school_size Body size representative of the player school.
 * @return Number of victims consumed per successful lunge.
 */
[[nodiscard]] unsigned lunge_appetite(Species species, float size, float school_size) noexcept;

/**
 * @brief State of one predator's telegraphed attack this tick.
 *
 * Heading is drawn as the dashed warning line during windup; ticks counts down
 * phase time; prey_remaining tracks how many more fish the current lunge may eat.
 */
struct Attack {
    AttackPhase phase = AttackPhase::idle; ///< Lifecycle stage; idle outside engagements.
    unsigned ticks = 0;                    ///< Ticks elapsed or remaining within the phase (phase-dependent).
    Vec2 heading{};                        ///< Lunge direction locked in during windup, used for the warning line.
    unsigned prey_remaining = 0;           ///< Victims still available to this lunge.
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const Attack&) const = default;
};

/**
 * @brief One fish: identity, kinematics and per-species state timers.
 *
 * Aggregates everything the steering/combat phases need; the Simulation keeps
 * two generations (current and next) so all decisions inside a tick read one
 * consistent snapshot. Field values are plain POD-style data kept comparable
 * for replay digests.
 */
struct Agent {
    /// Puffer inflation lasts this many ticks once triggered.
    static constexpr unsigned inflation_duration = 180;
    /// Puffer needs this long after deflating before it may inflate again.
    static constexpr unsigned inflation_cooldown = 360;
    /// Squid ink emission cooldown in ticks.
    static constexpr unsigned ink_cooldown = 420;
    /// Octopus camouflage re-use cooldown in ticks.
    static constexpr unsigned camouflage_cooldown = 360;
    /// Jellyfish sting cooldown in ticks between stings.
    static constexpr unsigned sting_cooldown = 180;
    /// Paralysis duration applied by jellyfish stings, in ticks.
    static constexpr unsigned paralysis_duration = 180;

    AgentId id;                        ///< Unique identifier starting at 1; also the stable sort key.
    Species species;                   ///< Which species table row describes this fish.
    Vec2 position;                     ///< Current center position in world units.
    Vec2 velocity{};                   ///< Movement vector in world units per second.
    float body_size = 14.0F;           ///< Visual/collision scale factor driving geometry fractions.
    Vec2 facing{1.0F, 0.0F};           ///< Unit-ish heading used by geometry, lures and drawing.
    std::optional<float> wild_health{};///< Hit points of NPCs; always empty for player school members.
    AgentId pursuit = 0;               ///< Target agent currently chased or attacked; 0 when not engaged.
    float patrol_depth = -1.0F;        ///< Depth fraction a wandering NPC tries to hold (-1 disables preference).
    unsigned sated_ticks = 0;          ///< Digestion pause countdown after eating; zero means hungry.
    Vec2 meal_position{};              ///< Where the last meal happened, nudging post-meal behaviour.
    Motion motion = Motion::cruise;    ///< AI steering mode selected last update.
    std::optional<std::size_t> hotspot{}; ///< Resource site this NPC patrols between, when any.
    Attack attack{};                   ///< Telegraphed attack state (predators only).
    AgentId pack_leader = 0;           ///< Leader coordinating this flanker during pack hunts; 0 otherwise.
    unsigned flank = 0;                ///< Position in the formation around the pack leader.
    unsigned trait_ticks = 0;  ///< Species-specific active/recovery timer.
    unsigned paralysis_ticks = 0;      ///< Remaining stunned time from a jellyfish sting.
    bool camouflaged = false;          ///< Octopus stealth flag shrinking visibility range.

    /**
     * @brief Whether this fish belongs to the controllable school.
     * @return True for Species::player individuals.
     */
    [[nodiscard]] bool player() const noexcept { return species == Species::player; }
    /**
     * @brief Whether the puffer is currently inflated.
     * @return True while the inflation window outlasts its own cooldown threshold.
     */
    [[nodiscard]] bool inflated() const noexcept {
        return species == Species::puffer && trait_ticks > inflation_cooldown;
    }
    /**
     * @brief Effective collision size including puffer inflation.
     * @return 1.8x body size for an inflated puffer, otherwise plain body_size.
     */
    [[nodiscard]] float size() const noexcept { return inflated() ? body_size * 1.8F : body_size; }
    /**
     * @brief Convert the current kinematic state into the geometric input type.
     * @return Pose composed of position, facing and effective size().
     */
    [[nodiscard]] Pose pose() const noexcept { return {position, facing, size()}; }
    /** @brief Exact member-wise equality for replay checks. @return True when every member compares equal. */
    bool operator==(const Agent&) const = default;
};

/**
 * @brief World-space position of the angler's glowing lure bulb.
 *
 * Offset combines forward reach along facing with a fixed sideways drop whose
 * sign flips depending on which way the angler faces.
 *
 * @param angler The angler agent rendering or targeting uses as reference.
 * @return Lure bulb centre outside the mouth circle, scaled by body size.
 */
[[nodiscard]] Vec2 angler_lure(const Agent& angler) noexcept;

/**
 * @brief Tick-scoped bite record published by resolve_combat().
 *
 * Consumers read these lists through Simulation accessors after step(); each
 * list is cleared at the beginning of every tick.
 */
struct BiteEvent {
    AgentId attacker;    ///< Initiator of the bite.
    AgentId victim;      ///< Receiving agent.
    float damage;        ///< Damage dealt (nominal when instantly lethal).
    Vec2 position;       ///< Victim position where the bite landed.
    bool lethal;         ///< True when this bite claimed the kill credit first.
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const BiteEvent&) const = default;
};

/**
 * @brief Food absorption record used for growth, breeding and HUD pulses.
 */
struct MealEvent {
    AgentId eater;   ///< School member that ate.
    AgentId prey;    ///< Prey agent id, or 0 when feeding on plankton or scraps.
    Vec2 position;   ///< Location of the meal for cue placement.
    float breeding;  ///< Breeding bar points actually gained this bite (after multipliers).
    float growth;    ///< Growth points credited toward the next level.
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const MealEvent&) const = default;
};

/**
 * @brief Removal record emitted when any agent dies in a tick.
 */
struct DeathEvent {
    AgentId agent;    ///< The departed agent.
    Species species;  ///< Its species, convenient for audio and HUD filtering.
    Vec2 position;    ///< Where it died, for effects placement.
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const DeathEvent&) const = default;
};

/**
 * @brief One plankton particle or one batch of carcass scraps.
 *
 * Plankton waits out respawn_ticks after harvest and then respawns at its
 * anchored hotspot (or anywhere in its zone when unanchored); scraps sink,
 * lose portions to feeding shrimp, and expire after scrap_duration ticks.
 */
struct Food {
    /// Collision radius of every food item, in world units.
    static constexpr float radius = 4.0F;
    /// Plankton respawn delay in ticks after being eaten.
    static constexpr unsigned respawn_ticks = 7 * 60;
    /// Total lifetime granted to freshly spawned scraps, in ticks.
    static constexpr unsigned scrap_duration = 8 * 60;
    Vec2 position;                     ///< Current location; drifts only for sinking scraps.
    unsigned cooldown_ticks = 0;       ///< Plankton respawn countdown; zero means ready-to-eat.
    std::optional<std::size_t> hotspot{}; ///< Anchoring resource site used for respawn placement.
    bool scraps = false;               ///< True for the limited-portion remains of an eaten NPC.
    unsigned lifetime = 0;             ///< Remaining scrap lifetime; unused by plain plankton.
    unsigned portions = 0;             ///< Bites still available from this scrap pile.
    /**
     * @brief Whether anyone may currently eat this item.
     * @return For scraps, alive with time and portions left; for plankton, out of cooldown.
     */
    [[nodiscard]] bool active() const noexcept {
        return scraps ? lifetime != 0 && portions != 0 : cooldown_ticks == 0;
    }
    /** @brief Exact member-wise equality for replay checks. @return True when every member compares equal. */
    bool operator==(const Food&) const = default;
};

/**
 * @brief A coral reef, kelp forest or hydrothermal vent resource site.
 *
 * Abundance regenerates one tick per tick up to full_abundance and is spent on
 * harvests; richer sites respawn their anchored food sooner.
 */
struct Hotspot {
    /// Starting (and maximum) abundance in tick-equivalents of regeneration.
    static constexpr unsigned full_abundance = 75 * 60;
    /// Abundance spent by a single plankton harvest here.
    static constexpr unsigned harvest_cost = 450;
    Vec2 center;          ///< Site centre kept fully inside the ocean bounds.
    float radius;         ///< Visual/effect radius in world units.
    Zone zone;            ///< Depth band containing the whole disc.
    unsigned abundance = full_abundance; ///< Remaining richness counter regenerated over time.
    /**
     * @brief Depletion level as a fraction in [0, 1].
     * @return Abundance divided by the full value.
     */
    [[nodiscard]] float richness() const noexcept { return static_cast<float>(abundance) / full_abundance; }
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const Hotspot&) const = default;
};

/**
 * @brief Temporary vision blocker released by squid when threatened.
 *
 * Observers inside one cloud cannot see targets covered by another cloud;
 * simulation code indexes clouds against agents each tick via index_ink().
 */
struct InkCloud {
    /// Occluding radius of every ink cloud, in world units.
    static constexpr float radius = 120.0F;
    /// Lifetime in ticks from emission until dissipating.
    static constexpr unsigned duration = 240;
    Vec2 center;              ///< Emission point fixed at release time.
    unsigned ticks = duration; ///< Ticks remaining before removal.
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const InkCloud&) const = default;
};

/**
 * @brief Complete observable state of one moment in the simulation.
 *
 * Deliberately plain data: no pointers or hidden behaviour, deep-comparable
 * for replay/lockstep checks, and directly serializable into digest().
 */
struct World {
    Vec2 size;                          ///< Ocean extents; both axes positive (20000 x 16000 in normal play).
    std::vector<Agent> agents;          ///< Every fish including players, sorted ascending by id.
    std::vector<Food> food{};           ///< Plankton particles and scraps.
    bool replenish_npcs = false;        ///< Whether wild populations get topped up on a timer.
    float breeding = 0.0F;              ///< Shared school reproduction bar toward breeding_goal.
    std::optional<Vec2> nursery;        ///< Safe birth anchor; absent disables refuge rules.
    std::vector<Hotspot> hotspots{};    ///< Resource sites laid out deterministically per seed.
    std::vector<InkCloud> ink{};        ///< Active squid ink clouds.
    /// Normal-play ocean shape: irregular walls narrowing into the abyss and an uneven floor
    /// (abyss/basin.hpp). False keeps the plain rectangle used by test arenas.
    bool basin = false;
    /**
     * @brief Convert a world position to its fractional depth used by zone lookups.
     * @param position Any point; only y is consulted.
     * @return Depth fraction in [0, 1] given an inside-bounds position.
     */
    [[nodiscard]] float depth_at(Vec2 position) const noexcept { return position.y / size.y; }
    /**
     * @brief Deep member-wise equality across all vectors.
     * @return True when every member, including each element of every vector, compares equal.
     */
    bool operator==(const World&) const = default;
};

/**
 * @brief Player command bundle consumed once per step.
 *
 * Plain value type; the input target is optional because menus may pause
 * aiming while keys still carry intent.
 */
struct PlayerInput {
    std::optional<Vec2> target; ///< World-space swim goal; empty keeps holding formation in place.
    bool sprint = false;        ///< Held sprint request gated by stamina rearm rules.
    bool spread = false;        ///< Spread-out stance request widening formations and foraging reach.
};

/// One-time achievements stored as bit flags so several can be latched together.
enum class Milestone : unsigned {
    first_birth = 1u << 0, twilight = 1u << 1, first_evolution = 1u << 2,
    midnight = 1u << 3, first_swarm = 1u << 4, victory = 1u << 5,
};

/**
 * @brief Bitset plus journal of achievement unlocks recorded during a run.
 */
struct Progress {
    unsigned milestones = 0;             ///< Latched bitmask over Milestone bits.
    std::optional<Milestone> latest;     ///< Most recently first-reached milestone, if any.
    /**
     * @brief Check whether a milestone has already been reached.
     * @param milestone Milestone bit to test.
     * @return True when the corresponding bit is set.
     */
    [[nodiscard]] bool reached(Milestone milestone) const noexcept;
    /**
     * @brief Latch a new milestone and update `latest`.
     *
     * Repeated records are ignored entirely, preserving the original unlock order.
     *
     * @param milestone Milestone bit to record.
     */
    void record(Milestone milestone) noexcept;
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const Progress&) const = default;
};

/**
 * @brief Display name of a milestone.
 * @param milestone Milestone to name.
 * @return Static string ("Leviathan eaten" etc.), or "" for an unknown value.
 */
[[nodiscard]] const char* milestone_name(Milestone milestone) noexcept;

/** @brief Cumulative outcomes for one simulation, including play after victory. */
struct RunStatistics {
    std::size_t peak_population = 0; ///< Largest school size reached during the run.
    std::uint64_t losses = 0;        ///< Player fish lost to predation over the run.
    std::uint64_t kills = 0;         ///< Prey killed or swallowed by the player school.
    std::vector<Upgrade> upgrades;   ///< Traits gained, in level order (repeats included).
    /** @brief Exact member-wise equality. @return True when every member compares equal. */
    bool operator==(const RunStatistics&) const = default;
};

/**
 * @brief Deterministic fixed-timestep engine owning world state, RNG and scheduling.
 *
 * The class is move-only because it owns a thread pool and worker scratch
 * buffers. All three backends observe the same committed snapshots per tick,
 * producing identical observable sequences for equal seeds; profile recording
 * and event lists are side outputs that never influence outcomes.
 */
class Simulation {
public:
    /// Fixed integration step in seconds; every externally visible time count derives from ticks.
    static constexpr double step_seconds = 1.0 / 60.0;
    /// Seed of the shipped default opening so recorded evidence stays reproducible.
    static constexpr std::uint32_t default_seed = 20261130u;
    /// Reproduction bar capacity; reaching it triggers one automatic birth.
    static constexpr float breeding_goal = 50.0F;
    /// Absolute maximum school size, reached at max_level; sizes fixed storage and validation.
    static constexpr std::size_t player_limit = 90;
    /// School capacity at level 1.
    static constexpr std::size_t base_school_capacity = 30;
    /// Extra school capacity granted by every level above the first.
    static constexpr std::size_t school_capacity_per_level = 10;
    /// Benchmark reference population used as the "full ocean" scale in experiments.
    static constexpr std::size_t world_limit = 6530;
    /// Ticks between wild-population replenishment passes (180 = 3 s).
    static constexpr unsigned replenishment_interval = 180;
    /// Digestion pause granted to any predator after consuming prey.
    static constexpr unsigned predator_rest = 180;
    /// Lunge commitment duration in ticks once windup completes.
    static constexpr unsigned lunge_ticks = 24;
    /// Recovery tail after a lunge before predators re-engage.
    static constexpr unsigned lunge_recovery = 36;
    /** @brief Number of ticks in the Leviathan's one-second warning. */
    static constexpr unsigned leviathan_windup = 60;
    /** @brief Number of recovery ticks after a Leviathan lunge takes no fish. */
    static constexpr unsigned leviathan_miss_recovery = 72;
    /** @brief Maximum fish the Leviathan can take in one lunge. */
    static constexpr unsigned leviathan_appetite = 6;
    /// Full health of the Leviathan, sized so a max-level school needs several lunge cycles to win.
    static constexpr float leviathan_health = 12000.0F;
    /// School bites that can land on the Leviathan in one tick; the rest find no room on its body.
    static constexpr unsigned leviathan_bite_slots = 8;
    /// Longest rest a bitten Leviathan keeps: it shakes the school off and turns on it again.
    static constexpr unsigned leviathan_bitten_rest = 60;
    /// Most Leviathans the abyss holds once the first has been eaten; each keeps its own lair.
    static constexpr std::size_t leviathan_limit = 3;
    /// Ticks after victory, and after each later Leviathan dies, before another one rises (60 s).
    static constexpr unsigned leviathan_return_ticks = 60 * 60;
    /// Horizontal distance between neighbouring Leviathan lairs on the abyss floor.
    static constexpr float leviathan_lair_spacing = 2000.0F;
    /// A new Leviathan does not rise at an empty lair while any school fish is this close to it.
    static constexpr float leviathan_rise_clearance = 1200.0F;
    /// Opening grace period in ticks during which predators avoid the nursery.
    static constexpr unsigned nursery_ticks = 12 * 60;
    /// Radius around the nursery where hostile spawning is avoided.
    static constexpr float nursery_radius = 620.0F;
    /** @brief Radius inside which players cannot be seen or bitten during the refuge window. */
    static constexpr float nursery_refuge_radius = 240.0F;
    /** @brief Exclusive expiry tick for the inner nursery refuge. */
    static constexpr unsigned nursery_refuge_ticks = 30 * 60;
    /// Final level reachable; the growth bar retires at this point.
    static constexpr unsigned max_level = 7;
    /// Stamina threshold required to start sprinting again after exhaustion.
    static constexpr unsigned sprint_restart = 36;
    /// Ticks within which another meal keeps the feeding combo alive.
    static constexpr unsigned combo_window = 120;
    /// Combo depth at which the meal that reaches it starts Frenzy.
    static constexpr unsigned frenzy_threshold = 15;
    /// Frenzy duration in ticks granted when the mode first engages (about 5 s).
    static constexpr unsigned frenzy_duration = 300;
    /// Ticks added to the Frenzy countdown by every whole fish swallowed while already frenzied (1 s):
    /// hunting faster than one fish per second sustains Frenzy indefinitely.
    static constexpr unsigned frenzy_extension = 60;
    /// Ceiling on the remaining Frenzy countdown before trait bonuses, in ticks (about 8 s). Total duration is
    /// unbounded while the school keeps hunting.
    static constexpr unsigned frenzy_max = 480;
    /// Base share of maximum stamina restored by one plankton or scrap meal, in percent.
    static constexpr unsigned feed_stamina_percent_base = 4;
    /// Largest share of maximum stamina a single meal may restore, in percent.
    static constexpr unsigned feed_stamina_percent_limit = 15;
    /// How much more stamina swallowing a whole fish restores compared to plankton.
    static constexpr unsigned swallowed_fish_stamina_factor = 2;
    /// Sprint bite damage multiplier against swarm-class prey while frenzied, replacing the normal 3x.
    static constexpr float frenzy_bite_multiplier = 4.0F;
    /// Ramp length in ticks for entering or leaving spread formation.
    static constexpr unsigned spread_transition = 24;

    /**
     * @brief Build the standard shipping opening with deterministic layout draws.
     *
     * Generates hotspots, species groups, plankton bands and initial food from
     * `seed`; throws std::invalid_argument when any constructed quantity fails
     * validation or exceeds execution_.population_limit.
     *
     * @param seed      RNG seed driving layout, spawns and all later randomness.
     * @param execution Backend/tuning selection validated in place.
     */
    explicit Simulation(std::uint32_t seed = default_seed, Execution execution = {});
    /**
     * @brief Adopt a caller-built world verbatim after full validation.
     *
     * Validates sizes, finiteness, id uniqueness and ordering, hotspot fit and
     * zone agreement, population limits and at most leviathan_limit Leviathans;
     * anything failing raises std::invalid_argument without partial adoption.
     *
     * @param world     Prepared snapshot; agent order may be resorted internally.
     * @param seed      RNG seed for subsequent behaviour.
     * @param execution Backend/tuning selection validated in place.
     */
    explicit Simulation(World world, std::uint32_t seed = default_seed, Execution execution = {});
    /** @brief Frees the worker pool; harmless while no parallel run is configured. */
    ~Simulation();
    /** @brief Move construction transfers backend resources cheaply. */
    Simulation(Simulation&&) noexcept;
    /**
     * @brief Move assignment mirrors the constructor's ownership transfer.
     * @return This simulation, now owning the moved-from state.
     */
    Simulation& operator=(Simulation&&) noexcept;
    /** @brief Copying is disabled: the simulation is uniquely owned and huge. */
    Simulation(const Simulation&) = delete;
    /** @brief Copy assignment is disabled alongside copy construction. */
    Simulation& operator=(const Simulation&) = delete;

    /**
     * @brief Advance the simulation by one fixed 1/60 s tick.
     *
     * The whole tick reads a single committed snapshot: steering, combat,
     * feeding and population updates are resolved centrally before new state
     * is published. Calls while game_over() are ignored without consuming time.
     * Enough growth raises at most one level per tick and applies that level's
     * trait_for_level() at once; level-ups never pause the simulation. Events (bites/meals/deaths/birth) are
     * cleared at entry and refilled; `profile` accumulates per-phase timings
     * when requested.
     *
     * @param input   Player command for this tick (target point, sprint, spread).
     * @param profile Optional timing output; pass nullptr when not needed.
     */
    void step(const PlayerInput& input = {}, TickProfile* profile = nullptr);
    /** @brief Replace execution resources between ticks without changing committed state.
     * @param execution Backend, grid size and workers; population limit must remain unchanged.
     */
    void set_execution(Execution execution);
    /**
     * @brief Effective backend configuration after constructor normalization.
     * @return The normalized execution settings in use.
     */
    [[nodiscard]] const Execution& execution() const noexcept { return execution_; }
    /**
     * @brief Full-state equality against another live simulation.
     *
     * Compares every observable field including RNG stream position so two
     * runs can be asserted interchangeable mid-flight.
     *
     * @param other Simulation to compare with.
     * @return True when all compared fields match exactly.
     */
    [[nodiscard]] bool same_state(const Simulation& other) const;
    /**
     * @brief Rolling hash of nearly all simulation state.
     *
     * FNV-style accumulation over world, agents, food, events, progress and a
     * copy of the RNG state; used as a compact replay fingerprint.
     *
     * @return 64-bit digest value valid for comparing two simulations bitwise.
     */
    [[nodiscard]] std::uint64_t digest() const;
    /** @brief Number of completed ticks since construction (or restart). @return Completed tick count. */
    [[nodiscard]] std::uint64_t tick() const noexcept { return tick_; }
    /**
     * @brief Read-only view of the full world snapshot.
     * @return Reference to the current world state, valid until the next step().
     */
    [[nodiscard]] const World& world() const noexcept { return world_; }
    /**
     * @brief Binary-search lookup of an agent by id.
     * @param id Identifier to find.
     * @return Pointer into world().agents, or nullptr when absent.
     */
    [[nodiscard]] const Agent* find_agent(AgentId id) const noexcept;
    /** @brief Number of surviving school members right now. @return Count of living school members. */
    [[nodiscard]] std::size_t population() const noexcept { return population_; }
    /**
     * @brief Centroid of all living school members.
     * @return Mean player position, or `{0, 0}` when nobody remains.
     */
    [[nodiscard]] Vec2 school_center() const noexcept;
    /** @brief Whether the entire school has been eaten. @return True once the population reaches zero. */
    [[nodiscard]] bool game_over() const noexcept { return population_ == 0; }
    /**
     * @brief Whether the victory milestone (Leviathan eaten) has latched.
     * @return True after the Leviathan has been eaten.
     */
    [[nodiscard]] bool won() const noexcept { return progress_.reached(Milestone::victory); }
    /**
     * @brief Lair a Leviathan returns to between attacks.
     *
     * The first Leviathan (and any id that holds no lair) uses the original lair at the centre of
     * the abyss floor. Leviathans that rise after victory get the lairs leviathan_lair_spacing to
     * its left and right, kept inside the open water.
     *
     * @param id Id of a Leviathan.
     * @return Lair position in world units.
     */
    [[nodiscard]] Vec2 leviathan_home(AgentId id) const noexcept;
    /** @brief Whether sprint thrust is currently active this tick. @return True while sprint thrust is applied. */
    [[nodiscard]] bool sprinting() const noexcept { return sprint_active_; }
    /**
     * @brief Spread-formation blend factor in [0, 1].
     * @return Elapsed spread ramp divided by its transition length.
     */
    [[nodiscard]] float spread() const noexcept { return static_cast<float>(spread_ticks_) / spread_transition; }
    /**
     * @brief Current plankton pickup reach around each fish.
     *
     * Scales base reach by perception upgrades plus the spread bonus factor.
     *
     * @return Reach radius in world units.
     */
    [[nodiscard]] float forage_radius() const noexcept { return 66.0F * effects_.perception * (1 + .6F * spread()); }
    /**
     * @brief Test whether a point sits inside any kelp forest hotspot.
     * @param center World-space point to test.
     * @return True inside any twilight-zone site's disc.
     */
    [[nodiscard]] bool kelp_at(Vec2 center) const noexcept;
    /**
     * @brief Read the stamina left after committed sprint costs and meal rewards.
     * @return Remaining stamina in ticks, bounded by the school's capacity.
     */
    [[nodiscard]] unsigned stamina() const noexcept { return stamina_; }
    /** @brief Shared reproduction bar amount toward breeding_goal. @return Current bar amount toward breeding_goal. */
    [[nodiscard]] float breeding() const noexcept { return world_.breeding; }
    /**
     * @brief Accumulated growth points toward the next level-up.
     * @return Growth points gained since the last level-up.
     */
    [[nodiscard]] float growth() const noexcept { return growth_; }
    /**
     * @brief Read the feeding chain used for growth, stamina, and Frenzy.
     * @return Number of meals in the current chain.
     */
    [[nodiscard]] unsigned feeding_combo() const noexcept { return feeding_combo_; }
    /**
     * @brief Read the Frenzy countdown.
     * @return Remaining ticks, or zero when Frenzy is inactive.
     */
    [[nodiscard]] unsigned frenzy() const noexcept { return frenzy_ticks_; }
    /**
     * @brief Whether the school is inside its Frenzy window right now.
     * @return True from the meal reaching frenzy_threshold until the countdown expires.
     */
    [[nodiscard]] bool frenzied() const noexcept { return frenzy_ticks_ != 0; }
    /**
     * @brief Growth scaling granted by the current combo chain.
     * @return Multiplier between 1.0 and 1.5 clamped by combo depth (10% per step up to 5 steps).
     */
    [[nodiscard]] float growth_multiplier() const noexcept;
    /**
     * @brief Current evolution level starting at 1 and capped by max_level.
     * @return Level number, from 1 up to max_level.
     */
    [[nodiscard]] unsigned level() const noexcept { return level_; }
    /**
     * @brief Current school capacity; automatic births stop once population() reaches it.
     * @return base_school_capacity + school_capacity_per_level * (level() - 1), clamped to player_limit
     *         (30 at level 1, 90 at max_level). Rises on level-up; a level-up never removes fish.
     */
    [[nodiscard]] std::size_t school_capacity() const noexcept {
        return std::min(player_limit, base_school_capacity + school_capacity_per_level * (level_ - 1));
    }
    /** @brief Body size scale shared by every school member right now. @return Body size multiplier of the school. */
    [[nodiscard]] float body_size() const noexcept { return body_size_; }
    /**
     * @brief Growth still required for the next level.
     * @return Points needed; zero once max_level retires progression.
     */
    [[nodiscard]] float growth_needed() const noexcept;
    /**
     * @brief Stance toward one species given present player size.
     * @param species Species queried.
     * @return swallow/swarm/danger verdict via food_relation().
     */
    [[nodiscard]] FoodRelation relation_to(Species species) const noexcept;
    /**
     * @brief Whether this level-up newly unlocked eating that species.
     * @param species Species tested for a fresh unlock.
     * @return True when it became swallowable at this level but was not edible one level earlier.
     */
    [[nodiscard]] bool newly_edible(Species species) const noexcept;
    /** @brief Stacked stat multipliers accumulated through the traits gained. @return The combined trait effects. */
    [[nodiscard]] const EvolutionEffects& effects() const noexcept { return effects_; }
    /** @brief Achievement journal for HUD display. @return Reference to the milestone journal. */
    [[nodiscard]] const Progress& progress() const noexcept { return progress_; }
    /** @brief Read cumulative statistics; tick() and level() supply the current time and level.
     * @return Statistics for this run.
     */
    [[nodiscard]] const RunStatistics& statistics() const noexcept { return statistics_; }
    /**
     * @brief Bites emitted during the most recent completed step (cleared next call).
     * @return Bite events of the last step.
     */
    [[nodiscard]] const std::vector<BiteEvent>& last_bites() const noexcept { return bites_; }
    /** @brief Meals absorbed during the most recent completed step. @return Meal events of the last step. */
    [[nodiscard]] const std::vector<MealEvent>& last_meals() const noexcept { return meals_; }
    /** @brief Deaths recorded during the most recent completed step. @return Death events of the last step. */
    [[nodiscard]] const std::vector<DeathEvent>& last_deaths() const noexcept { return deaths_; }
    /**
     * @brief Id of the fish born during the most recent completed step, if any.
     * @return Id of the newborn fish, or std::nullopt when no fish was born.
     */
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
    /**
     * @brief Scale a hunter's detection distance for the player school.
     * @param hunter Hunter testing whether it can detect the school.
     * @return Multiplier applied to the hunter's base perception of player fish.
     */
    [[nodiscard]] float player_detection_scale(const Agent& hunter) const noexcept;
    void index_ink();
    void update_species();
    [[nodiscard]] bool visible_to(const Agent& target, Vec2 observer) const;
    [[nodiscard]] bool in_nursery_refuge(Vec2 position) const noexcept;
    void resolve_combat(TickProfile* profile);
    void update_food(TickProfile* profile);
    void eat(AgentId eater, AgentId prey, Vec2 position, float size, float breeding);
    void update_population();
    void replenish_population();
    void return_leviathans();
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
    unsigned frenzy_ticks_ = 0;
    unsigned level_ = 1;
    EvolutionEffects effects_;
    Progress progress_;
    RunStatistics statistics_;
    std::uint64_t tick_ = 0;
    std::array<AgentId, leviathan_limit> leviathan_lairs_{}; ///< Leviathan holding each lair; 0 is empty.
    unsigned leviathan_return_ = 0;                           ///< Ticks counted toward the next return.
};

}  // namespace abyss
