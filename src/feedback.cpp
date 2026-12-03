#include "feedback.hpp"

namespace abyss {

void CombatFeedback::record(const Simulation& simulation) {
    for (const auto& bite : simulation.last_bites()) {
        const auto* attacker = simulation.find_agent(bite.attacker);
        if (attacker && attacker->player() && !bite.lethal) add({Cue::bite, bite.position, simulation.tick()});
    }
    for (const auto& meal : simulation.last_meals()) add({Cue::meal, meal.position, simulation.tick()});
    for (const auto& death : simulation.last_deaths()) {
        if (death.species == Species::player) add({Cue::lost, death.position, simulation.tick()});
    }
    if (const auto id = simulation.last_birth()) {
        const auto* newborn = simulation.find_agent(*id);
        if (newborn) add({Cue::birth, newborn->position, simulation.tick()});
    }
}

void CombatFeedback::add(Feedback event) {
    cues_[next_] = event;
    next_ = (next_ + 1) % cues_.size();
}

}  // namespace abyss
