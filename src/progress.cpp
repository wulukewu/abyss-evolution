#include "abyss/simulation.hpp"

#include <algorithm>

namespace abyss {

bool Progress::reached(Milestone milestone) const noexcept {
    return (milestones & static_cast<unsigned>(milestone)) != 0;
}

void Progress::record(Milestone milestone) noexcept {
    if (!reached(milestone)) {
        milestones |= static_cast<unsigned>(milestone);
        latest = milestone;
    }
}

const char* milestone_name(Milestone milestone) noexcept {
    switch (milestone) {
    case Milestone::first_birth: return "First offspring";
    case Milestone::established_colony: return "Colony of four";
    case Milestone::twilight: return "Discovered Twilight";
    case Milestone::first_evolution: return "First evolution";
    case Milestone::midnight: return "Discovered Midnight";
    case Milestone::deep_survival: return "Deep survival achieved";
    }
    return "";
}

void Simulation::update_progress() noexcept {
    if (population() >= 4) {
        progress_.record(Milestone::established_colony);
    }

    const Agent* controlled = leader();
    if (controlled) {
        const Zone zone = zone_at(world_.depth_at(controlled->position));
        if (zone == Zone::twilight) {
            progress_.record(Milestone::twilight);
        } else if (zone == Zone::midnight) {
            progress_.record(Milestone::midnight);
        }
    }
    if (progress_.reached(Milestone::deep_survival)) {
        return;
    }
    const auto viable_in_midnight = [&](const Agent& agent) {
        return agent.colony == player_colony && agent.energy >= survival_energy
            && zone_at(world_.depth_at(agent.position)) == Zone::midnight;
    };
    const bool qualifying = controlled && viable_in_midnight(*controlled)
        && std::ranges::count_if(world_.agents, viable_in_midnight) >= static_cast<std::ptrdiff_t>(survival_population);
    progress_.midnight_ticks = qualifying ? progress_.midnight_ticks + 1 : 0;
    if (progress_.midnight_ticks == survival_ticks) {
        progress_.record(Milestone::deep_survival);
    }
}

}  // namespace abyss
