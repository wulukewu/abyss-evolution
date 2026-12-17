#include "abyss/simulation.hpp"
#include "abyss/basin.hpp"
#include "abyss/portable_math.hpp"

#include "profiling.hpp"
#include "thread_pool.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <thread>
#include <utility>

namespace abyss {

Simulation::Simulation(World world, std::uint32_t seed, Execution execution)
    : world_(std::move(world)), execution_(execution), random_(seed) {
    if (!is_finite(world_.size) || world_.size.x <= 0 || world_.size.y <= 0 ||
        !std::isfinite(world_.breeding) || world_.breeding < 0 || world_.breeding > breeding_goal ||
        world_.agents.size() > execution_.population_limit) {
        throw std::invalid_argument("Invalid world");
    }
    for (const auto& spot : world_.hotspots) {
        if (!is_finite(spot.center) || !std::isfinite(spot.radius) || spot.radius <= 0 ||
            spot.abundance > Hotspot::full_abundance ||
            spot.center.x - spot.radius < 0 || spot.center.x + spot.radius > world_.size.x ||
            spot.center.y - spot.radius < 0 || spot.center.y + spot.radius > world_.size.y ||
            zone_at(world_.depth_at({spot.center.x, spot.center.y - spot.radius})) != spot.zone ||
            zone_at(world_.depth_at({spot.center.x, spot.center.y + spot.radius})) != spot.zone ||
            (world_.basin && !inside_basin(world_, spot.center, spot.radius))) {
            throw std::invalid_argument("Invalid hotspot");
        }
    }
    for (const auto& food : world_.food) {
        if (!is_finite(food.position)) throw std::invalid_argument("Invalid food position");
        if (food.hotspot && *food.hotspot >= world_.hotspots.size()) throw std::invalid_argument("Invalid food hotspot");
    }
    // IDs are unique in every accepted world; duplicate sort keys are rejected below.
    std::ranges::sort(world_.agents, {}, &Agent::id);
    unsigned bosses = 0;
    for (auto& agent : world_.agents) {
        if (agent.id < next_id_ || !is_finite(agent.position) || !is_finite(agent.velocity) ||
            !is_finite(agent.facing) || !std::isfinite(agent.body_size) || agent.body_size <= 0) {
            throw std::invalid_argument("Invalid agent");
        }
        if (agent.hotspot && (*agent.hotspot >= world_.hotspots.size() || agent.player() ||
            world_.hotspots[*agent.hotspot].zone != species_parameters(agent.species).habitat)) {
            throw std::invalid_argument("Invalid agent hotspot");
        }
        next_id_ = static_cast<std::uint64_t>(agent.id) + 1;
        if (agent.player()) {
            agent.wild_health.reset();
            agent.body_size = body_size_;
            ++population_;
        } else {
            if (!agent.wild_health) {
                agent.wild_health = wild_health_capacity(agent.species, agent.body_size);
            }
            if (!std::isfinite(*agent.wild_health) || *agent.wild_health <= 0) {
                throw std::invalid_argument("Invalid wild health");
            }
            if (agent.species == Species::leviathan) {
                if (bosses < leviathan_limit) leviathan_lairs_[bosses] = agent.id;
                ++bosses;
            }
        }
    }
    if (population_ > player_limit || bosses > leviathan_limit) throw std::invalid_argument("Invalid population");
    statistics_.peak_population = population_;
    set_execution(execution);
}

void Simulation::set_execution(Execution execution) {
    if (execution.population_limit != execution_.population_limit) {
        throw std::invalid_argument("Cannot change simulation population limit");
    }
    SpatialGrid agents_grid, food_grid;
    if (execution.backend != Backend::brute) {
        agents_grid.configure(world_.size, execution.cell_size);
        food_grid.configure(world_.size, execution.cell_size);
    }
    std::unique_ptr<ThreadPool> pool;
    std::vector<WorkerScratch> worker_scratch;
    if (execution.backend == Backend::parallel) {
        if (execution.workers == 0) {
            execution.workers = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
        }
        if (execution.workers > 64) throw std::invalid_argument("Too many workers");
        worker_scratch.resize(execution.workers);
        pool = std::make_unique<ThreadPool>(execution.workers);
    } else {
        execution.workers = 0;
    }
    agents_grid_ = std::move(agents_grid);
    food_grid_ = std::move(food_grid);
    worker_scratch_ = std::move(worker_scratch);
    pool_ = std::move(pool);
    execution_ = execution;
}

Simulation::~Simulation() = default;
Simulation::Simulation(Simulation&&) noexcept = default;
Simulation& Simulation::operator=(Simulation&&) noexcept = default;

const Agent* Simulation::find_agent(AgentId id) const noexcept {
    const auto it = std::ranges::lower_bound(world_.agents, id, {}, &Agent::id);
    return it != world_.agents.end() && it->id == id ? &*it : nullptr;
}

Vec2 Simulation::school_center() const noexcept {
    Vec2 sum{};
    for (const auto& fish : world_.agents) {
        if (fish.player()) sum = sum + fish.position;
    }
    return population_ == 0 ? Vec2{} : sum * (1.0F / static_cast<float>(population_));
}

void Simulation::step(const PlayerInput& input, TickProfile* profile) {
    if (game_over()) return;
    if (profile) *profile = {};
    ++tick_;
    if (frenzy_ticks_ != 0) {
        // Frenzy outranks the combo window; its own expiry wipes the streak.
        if (--frenzy_ticks_ == 0) {
            feeding_combo_ = 0;
            last_meal_tick_ = 0;
        }
    } else if (feeding_combo_ != 0 && tick_ - last_meal_tick_ >= combo_window) {
        feeding_combo_ = 0;
        last_meal_tick_ = 0;
    }
    bites_.clear();
    meals_.clear();
    deaths_.clear();
    birth_.reset();
    const Vec2 center = school_center();
    const bool in_kelp = kelp_at(center);
    entered_kelp_ = in_kelp && !school_in_kelp_;
    school_in_kelp_ = in_kelp;
    Vec2 target = input.target && is_finite(*input.target) ? *input.target : center;
    target.x = std::clamp(target.x, 0.0F, world_.size.x);
    target.y = std::clamp(target.y, 0.0F, world_.size.y);
    // A cursor in the rock aims at the nearest open water; when rock lies between the school and
    // that point, the school follows the open water toward it instead of pressing on the wall.
    if (world_.basin) {
        target = confine_to_basin(world_, target, 40.0F);
        target = confine_to_basin(world_, basin_waypoint(world_, center, target), 40.0F);
    }

    // While frenzied, sprinting engages on demand and costs no stamina.
    const bool free_sprint = frenzy_ticks_ != 0;
    sprint_active_ = input.sprint && (free_sprint ||
        (sprint_active_ ? stamina_ > 0 : !sprint_held_ && stamina_ >= sprint_restart));
    sprint_held_ = input.sprint;
    if (!free_sprint) {
        if (sprint_active_) stamina_ -= std::min(2u, stamina_);
        else stamina_ = std::min(stamina_ + 1, effects_.sprint_capacity);
    }
    if (input.spread && spread_ticks_ < spread_transition) ++spread_ticks_;
    if (!input.spread && spread_ticks_ > 0) --spread_ticks_;

    const bool indexed = execution_.backend != Backend::brute;
    {
        const PhaseTimer timer(profile, Phase::index);
        if (indexed) {
            agents_grid_.rebuild(world_.agents);
            food_grid_.rebuild(world_.food);
        } else {
            brute_x_.resize(world_.agents.size());
            brute_y_.resize(world_.agents.size());
        }
        next_agents_.resize(world_.agents.size());
        player_indices_.clear();
        max_size_ = 0.0F;
        school_paralyzed_ = false;
        for (std::size_t i = 0; i < world_.agents.size(); ++i) {
            const auto& fish = world_.agents[i];
            max_size_ = std::max(max_size_, fish.size());
            if (fish.player()) {
                player_indices_.push_back(i);
                school_paralyzed_ = school_paralyzed_ || fish.paralysis_ticks != 0;
            }
            if (!indexed) {
                brute_x_[i] = fish.position.x;
                brute_y_[i] = fish.position.y;
            }
        }
    }
    index_ink();
    scrap_slots_.clear();
    for (std::size_t i = 0; i < world_.food.size(); ++i) {
        if (world_.food[i].scraps && world_.food[i].active()) scrap_slots_.push_back(i);
    }
    scrap_claims_.assign(world_.agents.size(), std::nullopt);
    plan_hunts();
    std::array<Vec2, player_limit> slots{};
    Vec2 mean_slot{};
    if (population_ > 3 || (population_ > 1 && spread_ticks_ != 0)) {
        // A compact spiral gives larger schools room to steer without piling onto the same point.
        const float spacing = (11.0F + body_size_ * 0.42F) *
            (population_ > 3 ? 1 + 1.2F * spread() : 2.2F * spread());
        for (std::size_t rank = 0; rank < population_; ++rank) {
            const auto index = static_cast<float>(rank);
            // portable_math::sin_cos accepts [-128, 128] radians; wrap the golden-angle spiral for the
            // larger schools that capacity growth allows (rank 54 and up). Smaller ranks are unchanged.
            float angle = index * 2.39996323F;
            while (angle > 120.0F) angle -= 6.28318530718F;
            const auto heading = portable_math::sin_cos(angle);
            slots[rank] = Vec2{static_cast<float>(heading.cos), static_cast<float>(heading.sin)} *
                          (spacing * std::sqrt(index));
            mean_slot = mean_slot + slots[rank];
        }
        mean_slot = mean_slot * (1.0F / static_cast<float>(population_));
    }
    const auto move_range = [&](std::size_t begin, std::size_t end, WorkerScratch& local, TickProfile* detail) {
        auto player_index = std::ranges::lower_bound(player_indices_, begin);
        for (auto i = begin; i < end; ++i) {
            Vec2 offset{};
            if (player_index != player_indices_.end() && *player_index == i) {
                offset = slots[static_cast<std::size_t>(player_index - player_indices_.begin())] - mean_slot;
                ++player_index;
            }
            next_agents_[i] = move_agent(world_.agents[i], target, offset, hunt_orders_[i], scrap_claims_[i], local, detail);
        }
    };
    if (pool_) {
        {
            const PhaseTimer timer(profile, Phase::dispatch);
            for (auto& scratch : worker_scratch_) scratch.profile = {};
            pool_->run(world_.agents.size(), [&](std::size_t worker, std::size_t begin, std::size_t end) {
                auto& local = worker_scratch_[worker];
                move_range(begin, end, local, profile ? &local.profile : nullptr);
            });
        }
        if (profile) {
            for (const auto& scratch : worker_scratch_) {
                for (std::size_t i = 0; i < phase_names.size(); ++i) {
                    profile->nanoseconds[i] += scratch.profile.nanoseconds[i];
                }
                profile->neighbor_candidates += scratch.profile.neighbor_candidates;
                profile->threat_candidates += scratch.profile.threat_candidates;
                profile->forage_candidates += scratch.profile.forage_candidates;
            }
        }
    } else {
        move_range(0, world_.agents.size(), scratch_, profile);
    }
    resolve_combat(profile);
    update_species();
    update_food(profile);
    {
        const PhaseTimer timer(profile, Phase::population);
        update_population();
        world_.agents.swap(next_agents_);
        if (world_.replenish_npcs && tick_ % replenishment_interval == 0) replenish_population();
        if (won()) return_leviathans();
        update_evolution();
        update_progress();
    }
}

}  // namespace abyss
