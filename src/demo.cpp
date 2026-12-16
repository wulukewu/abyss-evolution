#include "demo.hpp"

#include "abyss/basin.hpp"

#include <algorithm>
#include <limits>

namespace abyss {

Simulation DemoRun::create(DemoScene scene, std::uint32_t seed, Execution execution) {
    Simulation run(seed, execution);
    if (scene == DemoScene::opening) return run;
    if (scene == DemoScene::extinction) {
        std::erase_if(run.world_.agents, [](const Agent& fish) { return fish.player(); });
        run.population_ = 0;
        return run;
    }
    if (scene == DemoScene::evolution) {
        run.growth_ = run.growth_needed() - 1;
        return run;
    }
    if (scene == DemoScene::status) {
        // Every wild behaviour driver idles so each staged effect holds its pose:
        // predators rest mid-digestion, species timers park mid-cycle, and ink
        // clouds linger far past their usual lifetime for inspection.
        // Anchor the stage on a real kelp forest so `kelp_at()` marks the cover tint.
        auto anchor = std::ranges::find_if(run.world_.hotspots,
            [](const Hotspot& spot) { return spot.zone == Zone::twilight; });
        const Vec2 stage = anchor != run.world_.hotspots.end() ? anchor->center
            : Vec2{run.world_.size.x * .5F, run.world_.size.y * .40F};
        move_school(run, stage);
        std::erase_if(run.world_.agents, [&](const Agent& fish) {
            return !fish.player() && length_squared(fish.position - stage) < 620.0 * 620.0;
        });
        for (unsigned i = 0; i < 4; ++i) add_fish(run);

        // Live id counter: add_fish() advanced run.next_id_ before staging began.
        const auto place = [&](Species species, Vec2 offset, float size,
                               unsigned trait_ticks, unsigned paralysis) {
            Agent fish{};
            fish.id = run.next_id_++;
            fish.species = species;
            fish.body_size = size > 0 ? size : species_parameters(species).size;
            fish.trait_ticks = trait_ticks;
            fish.paralysis_ticks = paralysis;
            // Park digestion toward the stage so the post-meal drift curls back
            // around the props instead of fleeing off-screen within seconds.
            fish.meal_position = run.school_center() + Vec2{180, 90};
            fish.wild_health = .85F * fish.body_size;
            fish.facing = {-1, 0};
            run.world_.agents.push_back(fish);
            return &run.world_.agents.back();
        };

        // Two stung school members over a jellyfish that has just finished a sting.
        const Vec2 jelly_spot = stage + Vec2{-90, -70};
        for (const int drift : {-26, 22}) {
            Agent victim{};
            victim.id = run.next_id_++;
            victim.species = Species::player;
            victim.position = stage + Vec2{static_cast<float>(drift), -60};
            victim.body_size = 14.0F;
            // Stagger sting ages so one fish shows a fresh strike and one a fading jolt.
            victim.paralysis_ticks = Agent::paralysis_duration - (drift < 0 ? 45u : 95u);
            run.world_.agents.push_back(victim);
            ++run.population_;
        }
        place(Species::jellyfish, jelly_spot, 0, 8u /*mid-cooldown*/, 0);

        // A squid's freshly released ink cloud, drawn from the committed snapshot.
        run.world_.ink.push_back({stage + Vec2{150, 55}, InkCloud::duration - 40});

        // One puffer fully inflated and one nearly deflated; both park at rest so
        // the elastic scale animation reads from a single screenshot pair.
        const auto inflate = [&](Vec2 offset, unsigned ticks) {
            (void)place(Species::puffer, offset, 0, ticks, 0);
        };
        inflate(stage + Vec2{-150, 105}, Agent::inflation_duration + Agent::inflation_cooldown - 40);
        inflate(stage + Vec2{-215, 165}, Agent::inflation_cooldown + 14);

        // An idle angler glowing at its lure nearby.
        place(Species::angler, stage + Vec2{205, -135}, 0, 0u, 0);

        std::ranges::sort(run.world_.agents, {}, &Agent::id);   // keep the constructor ordering contract
        return run;
    }
    const unsigned level = scene == DemoScene::twilight ? 3 : Simulation::max_level;
    while (run.level() < level) {
        grant_growth(run);
    }
    const bool twilight = scene == DemoScene::twilight;
    const Vec2 lair = basin_lair(run.world_, species_parameters(Species::leviathan).preferred_depth);
    const Vec2 center = twilight ? Vec2{9800, 7700} : lair - Vec2{205, 0};
    move_school(run, center);
    std::erase_if(run.world_.agents, [&](const Agent& fish) {
        return !fish.player() && fish.species != Species::leviathan &&
               length_squared(fish.position - center) < 540.0 * 540.0;
    });
    const unsigned groups = twilight ? 1 : 3;
    for (unsigned i = 0; i < groups; ++i) add_fish(run);
    if (twilight) {
        // A yellow, cooperative target and approaching flankers in the same view.
        run.add_wild(Species::squid, center + Vec2{145, 0}, 3.14159265F);
        for (const Vec2 offset : {Vec2{190, -85}, Vec2{230, -25}, Vec2{195, 92}}) {
            run.add_wild(Species::barracuda, center + offset, 3.14159265F);
        }
    }
    return run;
}

void DemoRun::grant_growth(Simulation& run) {
    if (run.game_over()) return;
    run.growth_ = run.growth_needed();
    run.update_evolution();
}

void DemoRun::add_fish(Simulation& run) {
    if (run.game_over()) return;
    const auto center = run.school_center();
    const float spacing = 12 + .35F * run.body_size_;
    for (int i = -2; i <= 2 && run.population_ < run.school_capacity() &&
         run.world_.agents.size() < run.execution_.population_limit &&
         run.next_id_ <= std::numeric_limits<AgentId>::max(); ++i) {
        Vec2 position{std::clamp(center.x - spacing, 0.0F, run.world_.size.x),
                      std::clamp(center.y + i * spacing, 0.0F, run.world_.size.y)};
        if (run.world_.basin) position = confine_to_basin(run.world_, position, run.body_size_);
        run.world_.agents.push_back({static_cast<AgentId>(run.next_id_++), Species::player,
                                    position, {}, run.body_size_});
        ++run.population_;
    }
    run.statistics_.peak_population = std::max(run.statistics_.peak_population, run.population_);
}

void DemoRun::start_frenzy(Simulation& run) {
    if (run.game_over()) return;
    run.feeding_combo_ = std::max(run.feeding_combo_, Simulation::frenzy_threshold);
    run.last_meal_tick_ = run.tick_;
    run.frenzy_ticks_ = std::max(run.frenzy_ticks_, Simulation::frenzy_duration + run.effects_.frenzy_bonus);
}

void DemoRun::refill_stamina(Simulation& run) {
    if (run.game_over()) return;
    run.stamina_ = run.effects_.sprint_capacity;
}

bool DemoRun::weaken_leviathan(Simulation& run) {
    if (run.game_over()) return false;
    for (auto& fish : run.world_.agents) {
        if (fish.species != Species::leviathan || !fish.wild_health) continue;
        *fish.wild_health = std::min(*fish.wild_health, leviathan_last_health);
        return true;
    }
    return false;
}

void DemoRun::move_school(Simulation& run, Vec2 center) {
    const auto offset = center - run.school_center();
    for (auto& fish : run.world_.agents) {
        if (!fish.player()) continue;
        fish.position = fish.position + offset;
        if (run.world_.basin) fish.position = confine_to_basin(run.world_, fish.position, run.body_size_);
        fish.velocity = {};
    }
}

void DemoRun::change_depth(Simulation& run) {
    if (run.game_over()) return;
    auto center = run.school_center();
    constexpr std::array next_depth{.42F, .78F, .10F};
    center.y = run.world_.size.y * next_depth[static_cast<unsigned>(zone_at(run.world_.depth_at(center)))];
    move_school(run, center);
}

}  // namespace abyss
