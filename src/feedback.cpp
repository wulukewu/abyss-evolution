#include "feedback.hpp"

#include <algorithm>

namespace abyss {

void CombatFeedback::add(Feedback event) {
    for (auto& cue : cues_) {
        if (cue.cue == event.cue && cue.subject == event.subject && event.tick - cue.tick < lifetime) {
            if (event.tick - cue.tick <= 9) {
                cue.amount += event.amount;
                cue.position = event.position;
            } else {
                cue = event;
            }
            return;
        }
    }
    cues_[next_] = event;
    next_ = (next_ + 1) % cues_.size();
}

void CombatFeedback::record(const Simulation& simulation, AgentId previous_leader, AgentId previous_target) {
    const auto tick = simulation.tick();
    const auto owns = [&](AgentId id) {
        if (const auto* fish = simulation.find_agent(id)) return fish->colony == player_colony;
        const auto dead = std::ranges::find(simulation.last_deaths(), id, &DeathEvent::agent);
        return dead != simulation.last_deaths().end() && dead->colony == player_colony;
    };
    const auto* leader = simulation.leader();
    for (const auto& bite : simulation.last_bites()) {
        if (owns(bite.victim)) {
            add({Cue::hurt, bite.victim, bite.position, tick, bite.damage});
        } else if (owns(bite.attacker)) {
            add({Cue::bite, bite.victim, bite.position, tick, bite.damage});
        }
    }
    for (const auto& meal : simulation.last_plankton()) {
        if (leader && leader->id == meal.eater) {
            add({Cue::plankton, meal.eater, leader->position, tick, meal.energy});
        }
    }
    for (const auto& meal : simulation.last_scavenges()) {
        if (owns(meal.eater)) {
            add({Cue::scavenge, meal.source, meal.position, tick, meal.energy});
        }
    }
    for (const auto& death : simulation.last_deaths()) {
        if (death.colony == player_colony) {
            add({death.cause == DeathCause::starvation ? Cue::starved : Cue::member_lost,
                 death.agent, death.position, tick});
        } else if (death.agent == previous_target && death.cause == DeathCause::injuries) {
            add({Cue::prey_down, death.agent, death.position, tick});
        }
    }
    if (leader && leader->id != previous_leader) {
        add({Cue::successor, leader->id, leader->position, tick});
    }
}

}  // namespace abyss
