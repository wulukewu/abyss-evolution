#include "demo.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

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

    const unsigned level = scene == DemoScene::twilight ? 3 : Simulation::max_level;
    while (run.level() < level) {
        grant_growth(run);
        const bool selected = run.choose_upgrade(run.evolution_options().front());
        if (!selected) throw std::logic_error("Missing demo upgrade");
    }
    run.statistics_.upgrades.clear();
    const bool twilight = scene == DemoScene::twilight;
    const Vec2 lair{run.world_.size.x * .5F,
                    run.world_.size.y * species_parameters(Species::leviathan).preferred_depth};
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
    if (run.choosing_ || run.game_over()) return;
    run.growth_ = run.growth_needed();
    run.update_evolution();
}

void DemoRun::add_fish(Simulation& run) {
    if (run.game_over()) return;
    const auto center = run.school_center();
    const float spacing = 12 + .35F * run.body_size_;
    for (int i = -2; i <= 2 && run.population_ < Simulation::player_limit &&
         run.world_.agents.size() < run.execution_.population_limit &&
         run.next_id_ <= std::numeric_limits<AgentId>::max(); ++i) {
        const Vec2 position{std::clamp(center.x - spacing, 0.0F, run.world_.size.x),
                            std::clamp(center.y + i * spacing, 0.0F, run.world_.size.y)};
        run.world_.agents.push_back({static_cast<AgentId>(run.next_id_++), Species::player,
                                    position, {}, run.body_size_});
        ++run.population_;
    }
    run.statistics_.peak_population = std::max(run.statistics_.peak_population, run.population_);
}

void DemoRun::move_school(Simulation& run, Vec2 center) {
    const auto offset = center - run.school_center();
    for (auto& fish : run.world_.agents) {
        if (!fish.player()) continue;
        fish.position = fish.position + offset;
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
