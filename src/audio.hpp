#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

namespace abyss {

enum class SoundCue { meal, lost, evolved, roar, sprint, birth, victory, extinct };

class GameAudio {
public:
    explicit GameAudio(bool enabled);
    ~GameAudio();
    GameAudio(const GameAudio&) = delete;
    GameAudio& operator=(const GameAudio&) = delete;

    void play(SoundCue cue);
    void update(const Simulation& run, float seconds);
    void toggle_mute();
    [[nodiscard]] bool muted() const noexcept { return muted_; }
    [[nodiscard]] bool available() const noexcept { return ready_; }

private:
    std::array<Music, 4> music_{};
    std::array<float, 4> gains_{};
    std::array<Sound, 8> sounds_{};
    bool ready_ = false;
    bool muted_ = false;
    bool near_boss_ = false;
    float meal_cooldown_ = 0;
};

}  // namespace abyss
