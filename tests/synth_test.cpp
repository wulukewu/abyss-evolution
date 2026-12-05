#include "hit_feel.hpp"
#include "synth.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <string>

namespace {
bool check(const char* name, const abyss::synth::Clip& clip, float min_seconds, float max_seconds) {
    float peak = 0;
    for (const float s : clip) {
        if (!std::isfinite(s)) { std::cerr << name << ": non-finite sample\n"; return false; }
        peak = std::max(peak, std::abs(s));
    }
    const float seconds = static_cast<float>(clip.size()) / abyss::synth::sample_rate;
    const bool ok = peak > .2F && peak <= 1.0F && seconds >= min_seconds && seconds <= max_seconds &&
                    std::abs(clip.front()) < .05F && std::abs(clip.back()) < .01F;
    if (!ok) std::cerr << name << ": peak=" << peak << " seconds=" << seconds << "\n";
    return ok;
}
}  // namespace

int main() {
    using namespace abyss::synth;
    bool ok = true;
    ok &= check("team_bite", team_bite(), .05F, .3F);
    ok &= check("predator_bite", predator_bite(), .05F, .3F);
    ok &= check("frenzy_start", frenzy_start(), .2F, 1.0F);
    ok &= check("frenzy_end", frenzy_end(), .2F, 1.0F);
    ok &= check("level_up", level_up(), .3F, 1.0F);
    ok &= check("leviathan_hit", leviathan_hit(), .3F, 1.0F);
    ok &= check("leviathan_lunge", leviathan_lunge(), .2F, 1.0F);
    for (unsigned step = 0; step < combo_steps; ++step) ok &= check("combo_tick", combo_tick(step), .03F, .15F);
    ok &= team_bite() == team_bite() && combo_tick(3) == combo_tick(3);  // deterministic
    ok &= combo_tick(0) != combo_tick(1);                                // pitch actually changes
    // HitFeel starts idle, caps its punch, and flashes expire without any simulation input.
    abyss::HitFeel feel;
    std::array<abyss::AgentFlash, 12> out{};
    ok &= feel.punch() == 0 && feel.active_flashes(out) == 0;
    feel.update(1.0F);
    ok &= feel.punch() == 0;
    if (!ok) std::cerr << "hit feel idle state wrong\n";
    if (ok) std::cout << "synth: all clips valid\n";
    return ok ? 0 : 1;
}
