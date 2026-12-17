/**
 * @file audio.hpp
 * @brief Sound cue enumeration and the RAII music/sound mixer adapting to gameplay state.
 */

#pragma once

#include "abyss/simulation.hpp"

#include "synth.hpp"

#include <raylib.h>

#include <array>

namespace abyss {

/// One-shot sound effects available during play; order matches the loaded effect table.
enum class SoundCue {
    meal, lost, evolved, roar, sprint, birth, victory, extinct,
    // Procedurally synthesised cues (see synth.hpp); they follow the embedded clips in the table.
    team_bite, predator_bite, frenzy_start, frenzy_end, level_up, leviathan_hit, leviathan_lunge
};

/**
 * @brief Owns the raylib audio device plus embedded music streams and effect clips.
 *
 * Construction with `enabled == false` (or a failing device) leaves ready_ as
 * false, making every call a cheap no-op. Update crossfades between three zone
 * ambient tracks and a boss-battle track with hysteresis around the Leviathan,
 * while each cue has a minimum repeat gap so rapid feeding does not machine-gun pops.
 */
class GameAudio {
public:
    /**
     * @brief Initialize the device and load four music streams plus eight effects from memory.
     * @param enabled Master switch; passing false skips all audio initialization.
     */
    explicit GameAudio(bool enabled);
    /** @brief Unloads streams/effects and closes the device when it was ever ready. */
    ~GameAudio();
    /** @brief Copying is disabled: the class owns native audio resources. */
    GameAudio(const GameAudio&) = delete;
    /** @brief Copy assignment is disabled alongside copy construction. */
    GameAudio& operator=(const GameAudio&) = delete;

    /**
     * @brief Fire one effect immediately, honouring mute state and the cue's repeat gap.
     * @param cue Which loaded effect clip to trigger.
     */
    void play(SoundCue cue);
    /**
     * @brief Play one rising-pitch combo tick; pitch follows the combo depth.
     * @param depth Current feeding combo (>= 2 to be audible); clamped to the available pitch steps.
     */
    void play_combo(unsigned depth);
    /**
     * @brief Advance music crossfades and stream decoding for this frame.
     * @param run     Current simulation providing school centre, zone and boss proximity.
     * @param seconds Frame delta in seconds used for gain ramps.
     */
    void update(const Simulation& run, float seconds);
    /** @brief Flip mute state, also silencing the master bus when active. */
    void toggle_mute();
    /**
     * @brief Set the three user volumes and the mute flag; applied immediately.
     * @param master Whole-bus volume 0..1.
     * @param music  Music volume 0..1, multiplied onto each track's own mix gain.
     * @param sfx    Effect volume 0..1, multiplied onto each cue's own volume.
     * @param muted  Mute flag (the master bus is silenced while set).
     */
    void set_levels(float master, float music, float sfx, bool muted);
    /**
     * @brief Current software mute flag (device availability independent).
     * @return True while audio is muted by the player.
     */
    [[nodiscard]] bool muted() const noexcept { return muted_; }
    /** @brief Whether a functioning audio device with loaded assets exists. @return True when sound can play. */
    [[nodiscard]] bool available() const noexcept { return ready_; }

private:
    std::array<Music, 4> music_{}; ///< Zone ambients plus the boss battle loop (index order per track table).
    std::array<float, 4> gains_{}; ///< Per-track crossfade gains maintained by update().
    std::array<Sound, 15> sounds_{}; ///< Loaded one-shots index-aligned with SoundCue.
    std::array<Sound, synth::combo_steps> combo_{}; ///< Synthesised combo ticks, one pitch per step.
    std::array<float, 15> base_{};    ///< Per-cue volume before the user sfx volume is applied.
    std::array<float, 15> cooldown_{}; ///< Remaining seconds gating repeats of each cue (rate limiting).
    float combo_cooldown_ = 0;        ///< Remaining seconds before another combo tick may play.
    bool ready_ = false;      ///< True after successful device init and asset loads.
    bool muted_ = false;      ///< User mute selection persisted across restarts within a process run.
    float master_ = 1.0F;     ///< User master volume.
    float music_volume_ = 1.0F; ///< User music volume multiplied onto each track gain.
    float sfx_volume_ = 1.0F; ///< User effect volume multiplied onto each cue volume.
    bool near_boss_ = false;  ///< Latched boss-proximity state selecting the battle track.
};

}  // namespace abyss
