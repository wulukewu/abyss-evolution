#pragma once

#include "abyss/execution.hpp"

#include <chrono>

namespace abyss {

class PhaseTimer {
public:
    PhaseTimer(TickProfile* profile, Phase phase) noexcept
        : profile_(profile), phase_(phase), start_(profile ? Clock::now() : Clock::time_point{}) {}

    ~PhaseTimer() { finish(); }
    PhaseTimer(const PhaseTimer&) = delete;
    PhaseTimer& operator=(const PhaseTimer&) = delete;

    void finish() noexcept {
        if (profile_) {
            profile_->nanoseconds[static_cast<std::size_t>(phase_)] +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start_).count();
            profile_ = nullptr;
        }
    }

private:
    using Clock = std::chrono::steady_clock;
    TickProfile* profile_;
    Phase phase_;
    Clock::time_point start_;
};

}  // namespace abyss
