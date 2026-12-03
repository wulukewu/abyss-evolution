#pragma once

#include "abyss/simulation.hpp"

namespace abyss {

enum class Cue { none, bite, meal, lost, birth, impact, streak, charge };
enum class Impact { none, kill, loss };

struct Feedback {
    Cue cue = Cue::none;
    Vec2 position{};
    std::uint64_t tick = 0;
    unsigned count = 0;
};

class CombatFeedback {
public:
    static constexpr std::uint64_t lifetime = 36;
    void record(const Simulation& simulation, float previous_size);
    [[nodiscard]] Impact take_impact() noexcept;
    [[nodiscard]] std::span<const Feedback> entries() const noexcept { return cues_; }

private:
    void add(Feedback event);
    std::array<Feedback, 24> cues_{};
    std::size_t next_ = 0;
    std::uint64_t last_kill_ = 0;
    std::uint64_t last_charge_ = 0;
    unsigned kill_streak_ = 0;
    Impact impact_ = Impact::none;
};

}  // namespace abyss
