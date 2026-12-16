/**
 * @file hit_feel.hpp
 * @brief Presentation-only "hit feel": turns one published simulation step into audio triggers, a short
 *        camera punch, brief white-hot body flashes and the wound timers behind health bars.
 *
 * observe() only reads the Simulation (bite/meal/death event lists, boss attack phase, Frenzy flag) after a
 * step and compares it with a small StepContext captured before the step. All state kept here is
 * presentation time in seconds advanced by update(); nothing is written back, nothing depends on the wall
 * clock and the class does not include raylib, so it cannot influence gameplay or replays. The punch is a
 * scalar the renderer turns into a render-only camera offset/zoom; mouse steering uses the stable camera.
 */

#pragma once

#include "abyss/simulation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>

namespace abyss {

/// One flashing body: strength in (0, 1] fades to 0 over HitFeel::flash_seconds.
struct AgentFlash {
    AgentId id = 0;     ///< Agent whose body is drawn white-hot.
    float strength = 0; ///< Remaining flash fraction (1 right after the bite).
};

/// Facts captured immediately before Simulation::step() that the post-step events are compared against.
struct StepContext {
    float body_size = 0;                          ///< Player body size before the step.
    bool frenzied = false;                        ///< Whether Frenzy was active before the step.
    AttackPhase boss_phase = AttackPhase::idle;   ///< Leviathan phase before the step (idle when absent).
};

/// Sound/impact triggers detected in one step; the caller maps them to GameAudio cues.
struct HitEvents {
    bool team_bite = false;      ///< The school bit something at least 60% of its own size.
    bool predator_bite = false;  ///< A non-Leviathan predator bit a school member without killing it.
    bool leviathan_hit = false;  ///< A Leviathan bite landed on the school.
    bool leviathan_miss = false; ///< A Leviathan lunge ended without landing a bite.
    bool lunge_start = false;    ///< The Leviathan entered its lunge phase.
    bool frenzy_start = false;   ///< Frenzy began this step.
    bool frenzy_end = false;     ///< Frenzy expired this step.
};

/// Render-only camera adjustment derived from a punch scalar.
struct PunchView {
    float dx = 0;       ///< Screen-space x offset in canvas units (pixels at 1:1).
    float dy = 0;       ///< Screen-space y offset in canvas units.
    float zoom = 1;     ///< Multiplier applied to the drawing camera zoom.
};

/**
 * @brief Map a punch scalar to the drawing-camera offset and zoom (about 4 px and 1% per unit).
 * @param punch Scalar from HitFeel::punch().
 * @param time  Presentation seconds driving the oscillation phase.
 * @return Offset/zoom for the render camera only; the steering camera never uses it.
 */
inline PunchView punch_view(float punch, float time) {
    return {4.0F * punch * std::sin(time * 137.0F), 3.0F * punch * std::cos(time * 151.0F), 1.0F + .01F * punch};
}

/**
 * @brief Camera punch scalar plus a few short-lived flashes, advanced in presentation time.
 */
class HitFeel {
public:
    /// Lifetime of a white-hot flash in seconds.
    static constexpr float flash_seconds = .08F;
    /// Time for the largest punch to decay to zero.
    static constexpr float punch_seconds = .15F;
    /// Upper bound of the punch scalar (the renderer scales it to a few pixels and ~1% zoom).
    static constexpr float punch_cap = 2.0F;
    /// How long a health bar stays up after the school's last bite on that fish.
    static constexpr float wound_seconds = 2.5F;
    /// Closing part of wound_seconds over which the health bar fades out.
    static constexpr float wound_fade_seconds = .6F;

    /**
     * @brief Inspect the step that just ran and trigger punches/flashes.
     * @param run     Simulation after the step (read-only).
     * @param before  State captured before the step.
     * @param boss    Id of the Leviathan if one exists, else nullopt.
     * @return Audio/impact triggers detected in this step.
     */
    HitEvents observe(const Simulation& run, const StepContext& before, std::optional<AgentId> boss) {
        HitEvents events;
        for (const auto& bite : run.last_bites()) {
            const auto* attacker = run.find_agent(bite.attacker);
            if (!attacker) continue;
            const auto* victim = run.find_agent(bite.victim);
            if (attacker->player()) {
                if (victim && !victim->player()) add_wound(victim->id);
                if (!victim) {
                    // A kill: the body is gone, so judge by the recorded death (the existing kill shake covers it).
                    for (const auto& death : run.last_deaths()) {
                        if (death.agent == bite.victim && species_parameters(death.species).size >= before.body_size * .6F) {
                            events.team_bite = true;
                        }
                    }
                } else if (victim->body_size >= before.body_size * .6F) {
                    events.team_bite = true;
                    add_light_punch(.5F);
                    add_flash(victim->id);
                } else {
                    add_flash(victim->id);
                }
            } else if (victim && victim->player()) {
                add_flash(victim->id);
                if (attacker->species == Species::leviathan) {
                    events.leviathan_hit = true;
                    lunge_landed_ = true;
                    add_punch(2.0F);
                } else if (!bite.lethal) {
                    events.predator_bite = true;
                    add_light_punch(.6F);
                }
            }
        }
        for (const auto& death : run.last_deaths()) {
            if (death.species == Species::player) add_punch(1.0F);
        }
        events.frenzy_start = run.frenzied() && !before.frenzied;
        events.frenzy_end = !run.frenzied() && before.frenzied;
        const auto* leviathan = boss ? run.find_agent(*boss) : nullptr;
        const auto phase = leviathan ? leviathan->attack.phase : AttackPhase::idle;
        if (phase == AttackPhase::lunge && before.boss_phase != AttackPhase::lunge) {
            lunge_landed_ = false;
            events.lunge_start = true;
        }
        if (before.boss_phase == AttackPhase::lunge && phase != AttackPhase::lunge) {
            // Only count a miss when the lunge was close enough to be felt; the strong shake is local.
            const bool near = leviathan &&
                length_squared(leviathan->position - run.school_center()) < 750.0 * 750.0;
            if (!lunge_landed_ && near) {
                events.leviathan_miss = true;
                add_punch(1.2F);
            }
        }
        return events;
    }

    /**
     * @brief Advance presentation time: decay the punch and age the flashes.
     * @param seconds Frame delta in seconds.
     */
    void update(float seconds) {
        lockout_ = std::max(0.0F, lockout_ - seconds);
        punch_ = std::max(0.0F, punch_ - seconds * punch_cap / punch_seconds);
        for (auto& flash : flashes_) flash.left = std::max(0.0F, flash.left - seconds);
        for (auto& wound : wounds_) wound.left = std::max(0.0F, wound.left - seconds);
    }
    /** @brief Drop all effects (menus, restarts). */
    void clear() { punch_ = 0; lockout_ = 0; flashes_ = {}; wounds_ = {}; }
    /** @brief Current punch scalar in [0, punch_cap]. @return Punch strength in [0, punch_cap]. */
    [[nodiscard]] float punch() const noexcept { return punch_; }
    /**
     * @brief Copy the live flashes (strength > 0) into `out`.
     * @param out Destination storage.
     * @return Number of entries written.
     */
    std::size_t active_flashes(std::span<AgentFlash> out) const noexcept {
        std::size_t n = 0;
        for (const auto& flash : flashes_) {
            if (flash.left > 0 && n < out.size()) out[n++] = {flash.id, flash.left / flash_seconds};
        }
        return n;
    }

    /**
     * @brief Copy the fish the school bit recently (health bar shown) into `out`.
     *
     * Strength stays 1 until the last wound_fade_seconds, then fades to 0.
     *
     * @param out Destination storage.
     * @return Number of entries written.
     */
    std::size_t active_wounds(std::span<AgentFlash> out) const noexcept {
        std::size_t n = 0;
        for (const auto& wound : wounds_) {
            if (wound.left > 0 && n < out.size()) out[n++] = {wound.id, std::min(1.0F, wound.left / wound_fade_seconds)};
        }
        return n;
    }

private:
    struct Slot { AgentId id = 0; float left = 0; };
    void add_punch(float amount) { punch_ = std::min(punch_cap, std::max(punch_, amount)); }
    /// Small bite punches re-arm at most every 0.12 s so a sustained chew reads as a pulse, not a steady shake.
    void add_light_punch(float amount) {
        if (lockout_ > 0) return;
        lockout_ = .12F;
        add_punch(amount);
    }
    void add_flash(AgentId id) {
        for (auto& slot : flashes_) {
            if (slot.id == id) { slot.left = flash_seconds; return; }
        }
        auto weakest = std::ranges::min_element(flashes_, {}, &Slot::left);
        *weakest = {id, flash_seconds};
    }

    /// Refresh (or claim the oldest slot for) the health-bar timer of a fish the school just bit.
    void add_wound(AgentId id) {
        for (auto& slot : wounds_) {
            if (slot.id == id) { slot.left = wound_seconds; return; }
        }
        auto oldest = std::ranges::min_element(wounds_, {}, &Slot::left);
        *oldest = {id, wound_seconds};
    }

    float punch_ = 0;
    float lockout_ = 0;
    bool lunge_landed_ = false;
    std::array<Slot, 12> flashes_{};
    std::array<Slot, 16> wounds_{};
};

}  // namespace abyss
