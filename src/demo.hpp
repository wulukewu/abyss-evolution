/**
 * @file demo.hpp
 * @brief Demo-mode scenes: labeled presets that jump straight to a moment of a run for presentations.
 */
#pragma once

#include "abyss/simulation.hpp"

namespace abyss {

/// Preset moments a demo run can start from, in the order the demo menu lists them.
enum class DemoScene { opening, twilight, evolution, leviathan, extinction, status };
/// Menu labels of the demo scenes, indexed by DemoScene.
inline constexpr std::array demo_scene_names{
    "Opening", "Twilight swarm", "About to evolve", "Leviathan battle", "Extinction",
    "Status effects"
};

/** @brief Desktop-only construction and shortcuts for explicitly labeled demo runs. */
class DemoRun {
public:
    /** @brief Build a fresh scene with reproducible positions and RNG.
     * @param scene Requested preset.
     * @param seed Seed for the underlying ocean.
     * @param execution Backend settings to carry into the preset.
     * @return A new, independent demonstration simulation.
     */
    static Simulation create(DemoScene scene, std::uint32_t seed, Execution execution);
    /** @brief Fill the growth bar and apply the level-up at once. @param run Active demo simulation. */
    static void grant_growth(Simulation& run);
    /** @brief Add up to five fish. @param run Active demo simulation. */
    static void add_fish(Simulation& run);
    /** @brief Move to the next depth band. @param run Active demo simulation. */
    static void change_depth(Simulation& run);

private:
    static void move_school(Simulation& run, Vec2 center);
};

}  // namespace abyss
