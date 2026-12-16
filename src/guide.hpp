/**
 * @file guide.hpp
 * @brief First-run onboarding hints derived from published simulation state (presentation only).
 *
 * The guide never feeds back into the simulation. It watches the public read-only state each frame and
 * decides which single hint (if any) the renderer should fade in. Every hint shows at most once per
 * session, disappears early when the player does the thing it describes, and is silent while menus
 * are open. It is disabled in --demo-mode (unless --hints is passed) and with --no-hints.
 */

#pragma once

#include "abyss/simulation.hpp"

#include <cstdint>

namespace abyss {

/// Which lesson a hint teaches; the renderer picks its icon and accent from this.
enum class GuideTopic : unsigned { move, eat, danger, grow, deeper, twilight, midnight, goal };

/// What the renderer should currently draw for the onboarding panel.
struct GuideHint {
    const char* title = "";   ///< Headline, short imperative sentence; empty when nothing is shown.
    const char* detail = "";  ///< Optional second line in muted text; may be empty.
    float alpha = 0;          ///< Fade level in [0, 1]; zero means draw nothing.
    GuideTopic topic = GuideTopic::move; ///< Lesson being taught.
};

/**
 * @brief Decides which onboarding hint is visible, one at a time, with fade in/out.
 */
class Guide {
public:
    /**
     * @brief Construct the guide.
     * @param enabled False keeps every hint hidden for the whole session.
     */
    explicit Guide(bool enabled) : enabled_(enabled) {}

    /**
     * @brief Advance the guide by one rendered frame.
     * @param run     Simulation whose published state triggers and dismisses hints.
     * @param seconds Wall-clock seconds since the previous frame.
     * @param playing True only while the play screen is active and unpaused.
     */
    void update(const Simulation& run, float seconds, bool playing);

    /**
     * @brief Turn hints on or off mid-session; turning them off hides the current one at once.
     * @param enabled New state.
     */
    void set_enabled(bool enabled) noexcept {
        if (enabled_ && !enabled) { hint_.alpha = 0; active_ = none; level_alpha_ = 0; }
        enabled_ = enabled;
    }

    /** @brief Hint to draw this frame (alpha zero when none). @return Reference to the current hint. */
    [[nodiscard]] const GuideHint& hint() const noexcept { return hint_; }

    /** @brief Forget the previous run's baselines after a restart or demo-scene switch (hints stay "seen"). */
    void rebase() noexcept { baseline_ = false; active_ = none; }

private:
    static constexpr int none = -1;
    using Id = GuideTopic;

    [[nodiscard]] bool seen(Id id) const noexcept { return (seen_ >> static_cast<unsigned>(id)) & 1U; }
    void begin(Id id, float duration);

    bool enabled_;
    bool baseline_ = false;       ///< Whether the baselines below describe the current run.
    unsigned seen_ = 0;           ///< Bitmask of hints already shown this session.
    int active_ = none;           ///< Id currently showing.
    float age_ = 0;               ///< Seconds the active hint has been on screen.
    float limit_ = 0;             ///< Seconds before the active hint leaves on its own.
    bool leaving_ = false;        ///< Active hint is fading out.
    float level_alpha_ = 0;       ///< Smoothed fade level.
    float quiet_ = 0;             ///< Seconds to wait before the next hint may start.
    float playing_time_ = 0;      ///< Seconds of play seen so far.
    float growth_ = 0;            ///< Previous growth value to notice meals.
    float breeding_ = 0;
    unsigned level_ = 1;
    Vec2 start_{};                ///< School position when the baseline was taken.
    bool moved_ = false;          ///< School has travelled away from the start.
    bool ate_ = false;            ///< A meal (growth or breeding gain) was seen.
    bool fed_after_ = false;      ///< Set when the grow hint has been earned.
    GuideHint hint_{};
};

}  // namespace abyss
