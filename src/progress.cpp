#include "abyss/simulation.hpp"

namespace abyss {

bool Progress::reached(Milestone milestone) const noexcept {
    return (milestones & static_cast<unsigned>(milestone)) != 0;
}

void Progress::record(Milestone milestone) noexcept {
    if (reached(milestone)) return;
    milestones |= static_cast<unsigned>(milestone);
    latest = milestone;
}

const char* milestone_name(Milestone milestone) noexcept {
    switch (milestone) {
        case Milestone::first_birth: return "First birth";
        case Milestone::twilight: return "Entered the Twilight Zone";
        case Milestone::first_evolution: return "First evolution";
        case Milestone::midnight: return "Entered the Midnight Zone";
        case Milestone::first_swarm: return "First successful swarm";
        case Milestone::victory: return "Leviathan eaten";
    }
    return "";
}

void Simulation::update_progress() noexcept {
    if (game_over()) return;
    const auto zone = zone_at(world_.depth_at(school_center()));
    if (zone == Zone::twilight) progress_.record(Milestone::twilight);
    if (zone == Zone::midnight) progress_.record(Milestone::midnight);
}

}  // namespace abyss
