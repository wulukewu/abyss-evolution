/**
 * @file profiling.hpp
 * @brief Scope-guard timer funneling elapsed nanoseconds into TickProfile phase buckets.
 */

#pragma once

#include "abyss/execution.hpp"

#include <chrono>

namespace abyss {

/**
 * @brief RAII stopwatch adding its lifetime to one Phase bucket of a profile.
 *
 * Constructed with a null profile it does nothing; otherwise each scope exit
 * (or an explicit finish()) accumulates the measured duration, making nested
 * and parallel phases cheap to instrument without touching engine logic.
 */
class PhaseTimer {
public:
    /**
     * @brief Start timing when profiling is requested.
     * @param profile Destination accumulator, or nullptr for no-op behaviour.
     * @param phase   Bucket this guard's runtime belongs to.
     */
    PhaseTimer(TickProfile* profile, Phase phase) noexcept
        : profile_(profile), phase_(phase), start_(profile ? Clock::now() : Clock::time_point{}) {}

    /** @brief Alias into finish(); safe even after an earlier explicit finish. */
    ~PhaseTimer() { finish(); }
    /** @brief Copying is disabled: timers are strictly scoped guards. */
    PhaseTimer(const PhaseTimer&) = delete;
    /** @brief Copy assignment is disabled alongside copy construction. */
    PhaseTimer& operator=(const PhaseTimer&) = delete;

    /**
     * @brief Accumulate the interval since construction exactly once.
     *
     * The profile pointer clears itself after contributing, so calling both
     * explicitly and through destruction still books the time only once.
     */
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
