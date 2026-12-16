/**
 * @file synth.hpp
 * @brief Procedural short sound effects generated from math at startup (no audio assets, no licences).
 *
 * Every function returns mono float samples in [-1, 1] at synth::sample_rate. The code is pure and
 * deterministic: noise comes from a local xorshift generator seeded per cue, so the same build always
 * produces identical waveforms. It does not depend on raylib, the simulation or any clock, so it can
 * be unit-tested and exported to WAV files for inspection.
 */

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace abyss::synth {

/// Output rate of every generated clip.
inline constexpr int sample_rate = 44100;
/// Number of distinct combo-tick pitches (one per combo step, then clamped).
inline constexpr unsigned combo_steps = 8;

/// Mono clip of normalized float samples.
using Clip = std::vector<float>;

namespace detail {

inline constexpr float tau = 6.2831853F;

/// Small deterministic white-noise source (xorshift32).
struct Noise {
    std::uint32_t state;
    /** @brief Next sample in [-1, 1]. */
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state) / 2147483648.0F - 1.0F;
    }
};

/// One-pole low-pass filter; `k` in (0, 1] is the smoothing coefficient (1 = bypass).
struct LowPass {
    float y = 0;
    /** @brief Filter one sample. */
    float run(float x, float k) { return y += k * (x - y); }
};

/// Exponential decay envelope that reaches ~-60 dB (0.001) at `seconds`.
inline float decay(float t, float seconds) { return std::exp(-6.9078F * t / seconds); }

/// Linear attack ramp so clips never start with a click.
inline float attack(float t, float seconds) { return std::min(1.0F, t / seconds); }

/// Fade out the last `seconds` of a clip of length `total` to avoid an end click.
inline float tail(float t, float total, float seconds) { return std::clamp((total - t) / seconds, 0.0F, 1.0F); }

/// Build a clip of `seconds`, calling `voice(t, i)` for each sample, then normalize the peak to `peak`.
template <class Voice>
Clip make(float seconds, float peak, Voice voice) {
    Clip clip(static_cast<std::size_t>(seconds * sample_rate));
    float top = 0;
    for (std::size_t i = 0; i < clip.size(); ++i) {
        const float t = static_cast<float>(i) / sample_rate;
        clip[i] = voice(t) * tail(t, seconds, .006F);
        top = std::max(top, std::abs(clip[i]));
    }
    if (top > 0) for (auto& s : clip) s *= peak / top;
    return clip;
}

/// Sine whose frequency glides exponentially from `from` to `to` over `seconds`; keeps its own phase.
struct Sweep {
    float phase = 0;
    /** @brief Advance and return the next sample for the sweep at time t. */
    float run(float t, float seconds, float from, float to) {
        const float u = std::clamp(t / seconds, 0.0F, 1.0F);
        phase += tau * from * std::pow(to / from, u) / sample_rate;
        return std::sin(phase);
    }
};

}  // namespace detail

/// The school lands a bite on something big: 110 ms, 150->60 Hz thump plus a bright 3 ms-attack crunch.
/// @return The clip, peak-normalized, at sample_rate.
inline Clip team_bite() {
    detail::Noise noise{0x1234567U};
    detail::Sweep body;
    detail::LowPass crunch;
    return detail::make(.11F, .85F, [&](float t) {
        const float thump = body.run(t, .09F, 150, 60) * detail::decay(t, .09F);
        const float snap = crunch.run(noise.next(), .45F) * detail::decay(t, .035F) * .8F;
        return (thump + snap) * detail::attack(t, .002F);
    });
}

/// A predator bites a school member: 170 ms, dissonant 95->45 Hz drop with a gritty low-passed crunch.
/// @return The clip, peak-normalized, at sample_rate.
inline Clip predator_bite() {
    detail::Noise noise{0x7654321U};
    detail::Sweep body, tritone;
    detail::LowPass grit;
    return detail::make(.17F, .85F, [&](float t) {
        const float low = body.run(t, .14F, 95, 45) * detail::decay(t, .12F);
        const float dis = tritone.run(t, .14F, 134, 64) * detail::decay(t, .07F) * .45F;
        const float rough = grit.run(noise.next(), .22F) * detail::decay(t, .06F) * 1.1F;
        return (low + dis + rough) * detail::attack(t, .002F);
    });
}

/// Frenzy begins: 520 ms, rising 180->900 Hz sweep with a fifth above, over a sub hit at the start.
/// @return The clip, peak-normalized, at sample_rate.
inline Clip frenzy_start() {
    detail::Sweep lead, fifth, sub;
    return detail::make(.52F, .9F, [&](float t) {
        const float rise = std::pow(std::clamp(t / .42F, 0.0F, 1.0F), 1.4F);
        const float env = (.35F + .65F * rise) * detail::decay(std::max(0.0F, t - .30F), .22F);
        const float a = lead.run(t, .42F, 180, 900);
        const float b = fifth.run(t, .42F, 270, 1350) * .4F;
        const float hit = sub.run(t, .12F, 110, 45) * detail::decay(t, .16F) * 1.1F;
        return (a + b) * env * .55F * detail::attack(t, .01F) + hit;
    });
}

/// Frenzy ends: 450 ms, falling 700->140 Hz sweep through a closing low-pass, soft exhale.
/// @return The clip, peak-normalized, at sample_rate.
inline Clip frenzy_end() {
    detail::Noise noise{0x2468ACEU};
    detail::Sweep fall;
    detail::LowPass air;
    return detail::make(.45F, .6F, [&](float t) {
        const float tone = fall.run(t, .40F, 700, 140) * detail::decay(t, .26F);
        const float breath = air.run(noise.next(), .06F) * detail::decay(t, .30F) * 2.2F;
        return (tone * .8F + breath) * detail::attack(t, .01F);
    });
}

/// Combo step tick: 70 ms soft bell, pitch rising a pentatonic step per `step` (0..combo_steps-1) from 523 Hz.
/// @param step Current combo step; steps past combo_steps - 1 reuse the top pitch.
/// @return The clip, peak-normalized, at sample_rate.
inline Clip combo_tick(unsigned step) {
    constexpr std::array<float, combo_steps> semitones{0, 2, 4, 7, 9, 12, 14, 16};
    const float hz = 523.25F * std::pow(2.0F, semitones[std::min(step, combo_steps - 1)] / 12.0F);
    float phase = 0, phase2 = 0;
    return detail::make(.07F, .30F, [&](float t) {
        phase += detail::tau * hz / sample_rate;
        phase2 += detail::tau * hz * 2.76F / sample_rate;  // inharmonic partial gives a glassy bell colour
        return (std::sin(phase) + .25F * std::sin(phase2)) * detail::decay(t, .06F) * detail::attack(t, .002F);
    });
}

/// Level up: 650 ms bright arpeggio C5-E5-G5-C6 (60 ms apart), each note a decaying bell.
/// @return The clip, peak-normalized, at sample_rate.
inline Clip level_up() {
    constexpr std::array<float, 4> notes{523.25F, 659.25F, 783.99F, 1046.5F};
    return detail::make(.65F, .8F, [&](float t) {
        float sum = 0;
        for (std::size_t n = 0; n < notes.size(); ++n) {
            const float local = t - .06F * static_cast<float>(n);
            if (local < 0) continue;
            const float f = notes[n];
            sum += (std::sin(detail::tau * f * local) + .3F * std::sin(detail::tau * f * 2.0F * local)) *
                   detail::decay(local, .32F) * detail::attack(local, .003F);
        }
        return sum;
    });
}

/// Leviathan hit: 600 ms, 70->28 Hz boom with a low-passed noise slam and a long rumble tail.
/// @return The clip, peak-normalized, at sample_rate.
inline Clip leviathan_hit() {
    detail::Noise noise{0x1357BDFU};
    detail::Sweep boom;
    detail::LowPass slam;
    return detail::make(.6F, .95F, [&](float t) {
        const float low = boom.run(t, .5F, 70, 28) * detail::decay(t, .45F);
        const float noisy = slam.run(noise.next(), .12F) * detail::decay(t, .18F) * 2.0F;
        return (low + noisy) * detail::attack(t, .003F);
    });
}

/// Leviathan lunge whoosh: 380 ms, band-swept noise rising then falling (peak at 120 ms), no tonal core.
/// @return The clip, peak-normalized, at sample_rate.
inline Clip leviathan_lunge() {
    detail::Noise noise{0x0BADF00DU};
    detail::LowPass a, b;
    return detail::make(.38F, .55F, [&](float t) {
        const float u = std::clamp(t / .38F, 0.0F, 1.0F);
        const float k = .03F + .22F * std::sin(3.14159F * std::pow(u, .6F));
        const float band = a.run(noise.next(), k) - b.run(noise.next(), k * .25F);
        return band * std::sin(3.14159F * std::pow(u, .7F));
    });
}

}  // namespace abyss::synth
