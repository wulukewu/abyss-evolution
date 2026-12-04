#include "feedback.hpp"

#include <algorithm>
#include <utility>

namespace abyss {

void CombatFeedback::record(const Simulation& simulation, float previous_size, bool frenzy_bite) {
    const auto tick = simulation.tick();
    for (const auto& bite : simulation.last_bites()) {
        const auto* attacker = simulation.find_agent(bite.attacker);
        if (!attacker || !attacker->player() || bite.lethal) continue;
        if (simulation.sprinting() && (last_charge_ == 0 || tick - last_charge_ >= lifetime)) {
            add({Cue::charge, bite.position, tick, frenzy_bite ? 4u : 3u});
            last_charge_ = tick;
        } else if (!simulation.sprinting()) {
            add({Cue::bite, bite.position, tick});
        }
    }
    for (const auto& meal : simulation.last_meals()) {
        if (meal.prey == 0) {
            add({Cue::meal, meal.position, tick});
            continue;
        }
        constexpr unsigned streak_window = 120;
        if (tick - last_kill_ >= streak_window) kill_streak_ = 0;
        ++kill_streak_;
        last_kill_ = tick;
        const auto dead = std::ranges::lower_bound(simulation.last_deaths(), meal.prey, {}, &DeathEvent::agent);
        if (dead != simulation.last_deaths().end() && dead->agent == meal.prey &&
            species_parameters(dead->species).size >= previous_size * .60F) {
            add({Cue::impact, meal.position, tick});
            impact_ = std::max(impact_, Impact::kill);
        } else {
            add({Cue::meal, meal.position, tick});
        }
        if (kill_streak_ > 1) add({Cue::streak, meal.position, tick, kill_streak_});
    }
    for (const auto& death : simulation.last_deaths()) {
        if (death.species != Species::player) continue;
        add({Cue::lost, death.position, tick});
        impact_ = Impact::loss;
    }
    if (const auto id = simulation.last_birth()) {
        const auto* newborn = simulation.find_agent(*id);
        if (newborn) add({Cue::birth, newborn->position, simulation.tick()});
    }
}

Impact CombatFeedback::take_impact() noexcept {
    return std::exchange(impact_, Impact::none);
}

void CombatFeedback::add(Feedback event) {
    cues_[next_] = event;
    next_ = (next_ + 1) % cues_.size();
}

}  // namespace abyss
