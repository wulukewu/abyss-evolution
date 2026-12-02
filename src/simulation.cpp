#include "abyss/simulation.hpp"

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
        !std::isfinite(world_.satiety) || world_.satiety < 0 || world_.satiety > max_satiety ||
        world_.agents.size() > execution_.population_limit) {
        throw std::invalid_argument("Invalid world");
    }
    std::ranges::sort(world_.agents, {}, &Agent::id);
    unsigned bosses = 0;
    for (auto& agent : world_.agents) {
        if (agent.id < next_id_ || !is_finite(agent.position) || !is_finite(agent.velocity) ||
            !is_finite(agent.facing) || !std::isfinite(agent.body_size) || agent.body_size <= 0) {
            throw std::invalid_argument("Invalid agent");
        }
        next_id_ = static_cast<std::uint64_t>(agent.id) + 1;
        if (agent.player()) {
            agent.wild_health.reset();
            agent.body_size = body_size_;
            ++population_;
        } else {
            if (!agent.wild_health) {
                agent.wild_health = agent.species == Species::leviathan ? 420.0F : 0.85F * agent.body_size;
            }
            if (!std::isfinite(*agent.wild_health) || *agent.wild_health <= 0) {
                throw std::invalid_argument("Invalid wild health");
            }
            if (agent.species == Species::leviathan) ++bosses;
        }
    }
    if (population_ > player_limit || bosses > 1) throw std::invalid_argument("Invalid population");
    if (execution_.backend != Backend::brute) {
        agents_grid_.configure(world_.size, execution_.cell_size);
        food_grid_.configure(world_.size, execution_.cell_size);
    }
    if (execution_.backend == Backend::parallel) {
        if (execution_.workers == 0) {
            execution_.workers = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
        }
        if (execution_.workers > 64) throw std::invalid_argument("Too many workers");
        pool_ = std::make_unique<ThreadPool>(execution_.workers);
        worker_scratch_.resize(execution_.workers);
    } else {
        execution_.workers = 0;
    }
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
    if (game_over() || choosing_) return;
    if (profile) *profile = {};
    ++tick_;
    bites_.clear();
    meals_.clear();
    deaths_.clear();
    const Vec2 center = school_center();
    Vec2 target = input.target && is_finite(*input.target) ? *input.target : center;
    target.x = std::clamp(target.x, 0.0F, world_.size.x);
    target.y = std::clamp(target.y, 0.0F, world_.size.y);

    if (sprint_ticks_ > 0) --sprint_ticks_;
    if (sprint_cooldown_ > 0) --sprint_cooldown_;
    if (input.sprint && sprint_cooldown_ == 0 && world_.satiety >= effects_.sprint_cost) {
        world_.satiety -= effects_.sprint_cost;
        sprint_ticks_ = effects_.sprint_duration;
        sprint_cooldown_ = effects_.sprint_interval;
    }
    world_.satiety = std::max(0.0F, world_.satiety - static_cast<float>(step_seconds) *
        0.23F * static_cast<float>(population_) * depth_cost(world_.depth_at(center)));

    const bool indexed = execution_.backend != Backend::brute;
    {
        const PhaseTimer timer(profile, Phase::index);
        if (indexed) {
            agents_grid_.rebuild(world_.agents);
            food_grid_.rebuild(world_.food);
        }
        next_agents_.resize(world_.agents.size());
        player_indices_.clear();
        wild_indices_.clear();
        max_size_ = 0.0F;
        for (std::size_t i = 0; i < world_.agents.size(); ++i) {
            const auto& fish = world_.agents[i];
            max_size_ = std::max(max_size_, fish.body_size);
            (fish.player() ? player_indices_ : wild_indices_).push_back(i);
        }
    }
    std::array<Vec2, player_limit> slots{};
    Vec2 mean_slot{};
    if (population_ > 3) {
        // A compact spiral gives larger schools room to steer without piling onto the same point.
        const float spacing = 11.0F + body_size_ * 0.42F;
        for (std::size_t rank = 0; rank < population_; ++rank) {
            const auto index = static_cast<float>(rank);
            const float angle = index * 2.39996323F;
            slots[rank] = Vec2{std::cos(angle), std::sin(angle)} * (spacing * std::sqrt(index));
            mean_slot = mean_slot + slots[rank];
        }
        mean_slot = mean_slot * (1.0F / static_cast<float>(population_));
    }
    for (std::size_t rank = 0; rank < player_indices_.size(); ++rank) {
        const auto i = player_indices_[rank];
        next_agents_[i] = move_agent(world_.agents[i], target, slots[rank] - mean_slot, scratch_, profile);
    }
    if (pool_) {
        {
            const PhaseTimer timer(profile, Phase::dispatch);
            for (auto& scratch : worker_scratch_) scratch.profile = {};
            pool_->run(wild_indices_.size(), [&](std::size_t worker, std::size_t begin, std::size_t end) {
                auto& local = worker_scratch_[worker];
                for (std::size_t slot = begin; slot < end; ++slot) {
                    const auto i = wild_indices_[slot];
                    next_agents_[i] = move_agent(world_.agents[i], target, {}, local,
                                                 profile ? &local.profile : nullptr);
                }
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
        for (auto i : wild_indices_) {
            next_agents_[i] = move_agent(world_.agents[i], target, {}, scratch_, profile);
        }
    }
    resolve_combat(profile);
    update_food(profile);
    {
        const PhaseTimer timer(profile, Phase::population);
        update_population();
        world_.agents.swap(next_agents_);
        if (world_.replenish_npcs && tick_ % replenishment_interval == 0) replenish_population();
        update_evolution();
        update_progress();
    }
}

}  // namespace abyss
