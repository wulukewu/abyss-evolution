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
    // A school bite that leaves the fish alive opens a health bar, which fades and then expires.
    {
        using namespace abyss;
        Agent school{1, Species::player, {300, 200}, {}, species_parameters(Species::player).size};
        Agent prey{9, Species::lanternfish, {318, 200}, {}, 15};
        prey.wild_health = 100;
        Simulation run(World{{900, 900}, {school, prey}});
        run.step({Vec2{332, 200}});
        HitFeel wounds;
        wounds.observe(run, {school.body_size, false, AttackPhase::idle}, std::nullopt);
        std::array<AgentFlash, 16> bars{};
        const bool opened = run.last_bites().size() == 1 && wounds.active_wounds(bars) == 1 &&
                            bars[0].id == 9 && bars[0].strength == 1;
        wounds.update(HitFeel::wound_seconds - HitFeel::wound_fade_seconds * .5F);
        const bool fading = wounds.active_wounds(bars) == 1 && bars[0].strength > .4F && bars[0].strength < .6F;
        wounds.update(HitFeel::wound_fade_seconds);
        const bool expired = wounds.active_wounds(bars) == 0;
        if (!(opened && fading && expired)) std::cerr << "health bar timer wrong\n";
        ok &= opened && fading && expired;
    }
    if (ok) std::cout << "synth: all clips valid\n";
    return ok ? 0 : 1;
}
