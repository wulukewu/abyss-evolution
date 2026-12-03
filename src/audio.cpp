#include "audio.hpp"

#include "embedded_assets.hpp"

#include <algorithm>

namespace abyss {
namespace {

struct Clip {
    const char* format;
    const unsigned char* bytes;
    int size;
    float volume;
};

template <std::size_t N>
constexpr Clip clip(const char* format, const unsigned char (&bytes)[N], float volume) {
    return {format, bytes, static_cast<int>(N), volume};
}

using namespace assets;
constexpr std::array tracks{
    clip(".wav", abyss_aquaria, 0.36F), clip(".mp3", abyss_dark_fog, 0.27F),
    clip(".ogg", abyss_caverns, 0.31F), clip(".ogg", abyss_last_one, 0.30F),
};
constexpr std::array effects{
    clip(".ogg", abyss_pop, 0.30F), clip(".ogg", abyss_low_thud, 0.63F),
    clip(".ogg", abyss_shine, 0.58F), clip(".wav", abyss_roar, 0.50F),
    clip(".ogg", abyss_burst, 0.37F), clip(".wav", abyss_birth, 0.43F),
    clip(".ogg", abyss_win, 0.65F), clip(".ogg", abyss_lose, 0.60F),
};

}  // namespace

GameAudio::GameAudio(bool enabled) {
    if (!enabled) return;
    InitAudioDevice();
    ready_ = IsAudioDeviceReady();
    if (!ready_) return;

    for (std::size_t i = 0; i < tracks.size(); ++i) {
        const auto& asset = tracks[i];
        music_[i] = LoadMusicStreamFromMemory(asset.format, asset.bytes, asset.size);
        music_[i].looping = true;
    }
    for (std::size_t i = 0; i < effects.size(); ++i) {
        const auto& asset = effects[i];
        const Wave wave = LoadWaveFromMemory(asset.format, asset.bytes, asset.size);
        if (!IsWaveValid(wave)) continue;
        sounds_[i] = LoadSoundFromWave(wave);
        UnloadWave(wave);
        if (IsSoundValid(sounds_[i])) SetSoundVolume(sounds_[i], asset.volume);
    }
}

GameAudio::~GameAudio() {
    if (!ready_) return;
    for (const auto sound : sounds_) if (IsSoundValid(sound)) UnloadSound(sound);
    for (const auto music : music_) if (IsMusicValid(music)) UnloadMusicStream(music);
    CloseAudioDevice();
}

void GameAudio::play(SoundCue cue) {
    if (!ready_ || muted_) return;
    if (cue == SoundCue::meal) {
        if (meal_cooldown_ > 0) return;
        meal_cooldown_ = 0.14F;
    }
    const auto sound = sounds_[static_cast<std::size_t>(cue)];
    if (IsSoundValid(sound)) PlaySound(sound);
}

void GameAudio::update(const Simulation& run, float seconds) {
    if (!ready_) return;
    meal_cooldown_ = std::max(0.0F, meal_cooldown_ - seconds);
    const auto center = run.school_center();
    auto active = static_cast<std::size_t>(zone_at(run.world().depth_at(center)));
    // A wider exit threshold avoids oscillating between battle and ambient music.
    const float range = near_boss_ ? 950.0F : 750.0F;
    near_boss_ = active == static_cast<std::size_t>(Zone::midnight) && !run.won() &&
        std::any_of(run.world().agents.begin(), run.world().agents.end(), [&](const Agent& fish) {
            return fish.species == Species::leviathan && length_squared(fish.position - center) < range * range;
        });
    if (near_boss_) active = tracks.size() - 1;
    for (std::size_t i = 0; i < music_.size(); ++i) {
        const auto music = music_[i];
        if (!IsMusicValid(music)) continue;
        const bool selected = active == i && !run.game_over();
        gains_[i] = std::clamp(gains_[i] + (selected ? seconds : -seconds) / 1.45F, 0.0F, 1.0F);
        if (gains_[i] > 0) {
            SetMusicVolume(music, gains_[i] * tracks[i].volume);
            if (!IsMusicStreamPlaying(music)) PlayMusicStream(music);
            UpdateMusicStream(music);
        } else if (IsMusicStreamPlaying(music)) {
            StopMusicStream(music);
        }
    }
}

void GameAudio::toggle_mute() {
    muted_ = !muted_;
    if (ready_) SetMasterVolume(muted_ ? 0.0F : 1.0F);
}

}  // namespace abyss
