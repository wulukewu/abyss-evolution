/**
 * @file feedback.hpp
 * @brief Short-lived on-screen cue journal translating simulation events into presentation pulses.
 */

#pragma once

#include "abyss/simulation.hpp"

namespace abyss {

/// Visual/audio-adjacent categories rendered by the HUD layer.
enum class Cue { none, bite, meal, lost, birth, impact, streak, charge };
/// Frame-level trigger consumed exactly once for shake/flash effects.
enum class Impact { none, kill, loss };

/**
 * @brief One recorded cue instance kept in a fixed ring buffer.
 */
struct Feedback {
    Cue cue = Cue::none;       ///< Category controlling how the renderer responds.
    Vec2 position{};           ///< World-space anchor used to place circles and rings.
    std::uint64_t tick = 0;    ///< Tick when recorded; age versus CombatFeedback::lifetime fades it out.
    unsigned count = 0;        ///< Optional counter (e.g. current kill-streak length).
};

/**
 * @brief Accumulates per-frame combat cues from Simulation event lists.
 *
 * record() inspects last_bites()/last_meals()/last_deaths()/last_birth(), keeps
 * at most one ring of recent entries, tracks sprint charges and kill streaks,
 * and latches frame Impacts until take_impact() consumes them.
 */
class CombatFeedback {
public:
    /// Cues older than this many ticks are treated as expired by consumers.
    static constexpr std::uint64_t lifetime = 36;
    /**
     * @brief Ingest this tick's simulation events into cue slots.
     * @param simulation    Run stepped just before this call.
     * @param previous_size Player body size before stepping, used to score impact heaviness.
     * @param frenzy_bite   Whether Frenzy was active during this tick's combat.
     */
    void record(const Simulation& simulation, float previous_size, bool frenzy_bite);
    /**
     * @brief Consume the pending kill/loss impact.
     * @return The latched Impact, resetting internal state to Impact::none.
     */
    [[nodiscard]] Impact take_impact() noexcept;
    /**
     * @brief Ring-buffer view of recorded cues for the renderer to age-filter.
     * @return Span over the recorded cues.
     */
    [[nodiscard]] std::span<const Feedback> entries() const noexcept { return cues_; }

private:
    /** @brief Overwrite the next ring slot with an event. */
    void add(Feedback event);
    std::array<Feedback, 24> cues_{};   ///< Fixed-size ring storage holding recent cues.
    std::size_t next_ = 0;              ///< Next write index modulo array length.
    std::uint64_t last_kill_ = 0;       ///< Tick of the last lethal meal, gating streak windows.
    std::uint64_t last_charge_ = 0;     ///< Tick of the last emitted sprint-charge cue.
    unsigned kill_streak_ = 0;          ///< Consecutive fish eaten within the 120-tick streak window.
    Impact impact_ = Impact::none;      ///< Pending frame-level impact awaiting consumption.
};

}  // namespace abyss
