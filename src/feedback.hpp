#pragma once

#include "abyss/simulation.hpp"

#include <array>

namespace abyss {

enum class Cue { none, bite, hurt, plankton, scavenge, prey_down, member_lost, starved, successor };

struct Feedback {
    Cue cue = Cue::none;
    AgentId subject = 0;
    Vec2 position{};
    std::uint64_t tick = 0;
    float amount = 0.0F;
};

class CombatFeedback {
public:
    static constexpr std::uint64_t lifetime = 42;
    void record(const Simulation& simulation, AgentId previous_leader, AgentId previous_target);
    [[nodiscard]] std::span<const Feedback> entries() const noexcept { return cues_; }

private:
    void add(Feedback event);
    std::array<Feedback, 24> cues_{};
    std::size_t next_ = 0;
};

}  // namespace abyss
