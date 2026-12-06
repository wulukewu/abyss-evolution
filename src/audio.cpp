#include "audio.hpp"

#include "embedded_assets.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace abyss {
namespace {

struct Clip {
    const char* format;
    std::span<const unsigned char> (*bytes)();
    float volume;
};

using namespace assets;
constexpr Clip tracks[]{
    {".wav", abyss_aquaria, 0.36F}, {".mp3", abyss_dark_fog, 0.27F},
    {".ogg", abyss_caverns, 0.31F}, {".ogg", abyss_last_one, 0.30F},
};
constexpr Clip effects[]{
    {".ogg", abyss_pop, 0.30F}, {".ogg", abyss_low_thud, 0.63F},
    {".ogg", abyss_shine, 0.58F}, {".wav", abyss_roar, 0.50F},
    {".ogg", abyss_burst, 0.37F}, {".wav", abyss_birth, 0.43F},
    {".ogg", abyss_win, 0.65F}, {".ogg", abyss_lose, 0.60F},
};

/// Minimum seconds between two plays of each cue, index-aligned with SoundCue (0 = unlimited).
constexpr float cue_gap[]{.14F, 0, 0, 0, 0, 0, 0, 0, .09F, .12F, .30F, .30F, .30F, .35F, .50F};
static_assert(std::size(cue_gap) == 15, "one gap per SoundCue");
/// Playback volume of each synthesised cue, kept below the embedded clips so repeats stay comfortable.
constexpr float synth_volume[]{.55F, .55F, .50F, .42F, .55F, .70F, .40F};

/// Convert generated float samples into a 16-bit mono raylib sound; returns an invalid Sound on failure.
Sound make_sound(const synth::Clip& clip, float volume) {
    auto* pcm = static_cast<short*>(std::malloc(clip.size() * sizeof(short)));
    if (!pcm) return {};
    for (std::size_t i = 0; i < clip.size(); ++i) pcm[i] = static_cast<short>(std::clamp(clip[i], -1.0F, 1.0F) * 32767.0F);
    const Wave wave{static_cast<unsigned>(clip.size()), static_cast<unsigned>(synth::sample_rate), 16, 1, pcm};
    const Sound sound = LoadSoundFromWave(wave);  // copies the samples
    std::free(pcm);
    if (IsSoundValid(sound)) SetSoundVolume(sound, volume);
    return sound;
}

}  // namespace

GameAudio::GameAudio(bool enabled) {
    if (!enabled) return;
    InitAudioDevice();
    ready_ = IsAudioDeviceReady();
    if (!ready_) return;

    for (std::size_t i = 0; i < std::size(tracks); ++i) {
        const auto& asset = tracks[i];
        const auto bytes = asset.bytes();
        music_[i] = LoadMusicStreamFromMemory(asset.format, bytes.data(), static_cast<int>(bytes.size()));
        music_[i].looping = true;
    }
    for (std::size_t i = 0; i < std::size(effects); ++i) {
        const auto& asset = effects[i];
        const auto bytes = asset.bytes();
        const Wave wave = LoadWaveFromMemory(asset.format, bytes.data(), static_cast<int>(bytes.size()));
        if (!IsWaveValid(wave)) continue;
        sounds_[i] = LoadSoundFromWave(wave);
        UnloadWave(wave);
        base_[i] = asset.volume;
        if (IsSoundValid(sounds_[i])) SetSoundVolume(sounds_[i], asset.volume * sfx_volume_);
    }
    const synth::Clip synthesised[]{synth::team_bite(), synth::predator_bite(), synth::frenzy_start(),
                                    synth::frenzy_end(), synth::level_up(), synth::leviathan_hit(),
                                    synth::leviathan_lunge()};
    for (std::size_t i = 0; i < std::size(synthesised); ++i) {
        sounds_[std::size(effects) + i] = make_sound(synthesised[i], synth_volume[i]);
        base_[std::size(effects) + i] = synth_volume[i];
    }
    for (unsigned step = 0; step < synth::combo_steps; ++step) combo_[step] = make_sound(synth::combo_tick(step), .45F);
}

GameAudio::~GameAudio() {
    if (!ready_) return;
    for (const auto sound : combo_) if (IsSoundValid(sound)) UnloadSound(sound);
    for (const auto sound : sounds_) if (IsSoundValid(sound)) UnloadSound(sound);
    for (const auto music : music_) if (IsMusicValid(music)) UnloadMusicStream(music);
    CloseAudioDevice();
}

void GameAudio::play(SoundCue cue) {
    if (!ready_ || muted_) return;
    const auto index = static_cast<std::size_t>(cue);
    if (cooldown_[index] > 0) return;
    cooldown_[index] = cue_gap[index];
    const auto sound = sounds_[index];
    if (IsSoundValid(sound)) {
        SetSoundVolume(sound, base_[index] * sfx_volume_);
        PlaySound(sound);
    }
}

void GameAudio::play_combo(unsigned depth) {
    if (!ready_ || muted_ || depth < 2 || combo_cooldown_ > 0) return;
    combo_cooldown_ = .07F;
    const auto sound = combo_[std::min<std::size_t>(depth - 2, combo_.size() - 1)];
    if (IsSoundValid(sound)) {
        SetSoundVolume(sound, .45F * sfx_volume_);
        PlaySound(sound);
    }
}

void GameAudio::update(const Simulation& run, float seconds) {
    if (!ready_) return;
    for (auto& wait : cooldown_) wait = std::max(0.0F, wait - seconds);
    combo_cooldown_ = std::max(0.0F, combo_cooldown_ - seconds);
    const auto center = run.school_center();
    auto active = static_cast<std::size_t>(zone_at(run.world().depth_at(center)));
    // A wider exit threshold avoids oscillating between battle and ambient music.
    const float range = near_boss_ ? 950.0F : 750.0F;
    near_boss_ = active == static_cast<std::size_t>(Zone::midnight) && !run.won() &&
        std::any_of(run.world().agents.begin(), run.world().agents.end(), [&](const Agent& fish) {
            return fish.species == Species::leviathan && length_squared(fish.position - center) < range * range;
        });
    if (near_boss_) active = std::size(tracks) - 1;
    for (std::size_t i = 0; i < music_.size(); ++i) {
        const auto music = music_[i];
        if (!IsMusicValid(music)) continue;
        const bool selected = active == i && !run.game_over();
        gains_[i] = std::clamp(gains_[i] + (selected ? seconds : -seconds) / 1.45F, 0.0F, 1.0F);
        if (gains_[i] > 0) {
            SetMusicVolume(music, gains_[i] * tracks[i].volume * music_volume_);
            if (!IsMusicStreamPlaying(music)) PlayMusicStream(music);
            UpdateMusicStream(music);
        } else if (IsMusicStreamPlaying(music)) {
            StopMusicStream(music);
        }
    }
}

void GameAudio::toggle_mute() {
    muted_ = !muted_;
    if (ready_) SetMasterVolume(muted_ ? 0.0F : master_);
}

void GameAudio::set_levels(float master, float music, float sfx, bool muted) {
    master_ = std::clamp(master, 0.0F, 1.0F);
    music_volume_ = std::clamp(music, 0.0F, 1.0F);
    sfx_volume_ = std::clamp(sfx, 0.0F, 1.0F);
    muted_ = muted;
    if (ready_) SetMasterVolume(muted_ ? 0.0F : master_);
}

}  // namespace abyss
