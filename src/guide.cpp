/**
 * @file guide.cpp
 * @brief Trigger and dismissal rules of the onboarding guide.
 */

#include "guide.hpp"

#include <algorithm>
#include <cmath>

namespace abyss {
namespace {

struct Text { const char* title; const char* detail; };

constexpr Text texts[] = {
    {"Move the mouse to lead your school", "The school follows the cursor"},
    {"Eat plankton and smaller fish", "Green rim means edible; gold means gang up"},
    {"Red-rimmed predators are bigger than you", "Hold Left Mouse or Space to sprint away"},
    {"Fill the bar to grow", "Each level lets you choose a trait"},
    {"Dive deeper to find bigger prey", "Swim down; the water grows darker"},
    {"", ""},   // Twilight intro: text comes from the zone table.
    {"", ""},   // Midnight intro.
    {"The Leviathan waits in the abyss below", "Dash aside when it charges, then bite back"},
};

float smooth_step(float t) { t = std::clamp(t, 0.0F, 1.0F); return t * t * (3 - 2 * t); }

}  // namespace

void Guide::begin(Id id, float duration) {
    seen_ |= 1U << static_cast<unsigned>(id);
    active_ = static_cast<int>(id);
    age_ = 0;
    limit_ = duration;
    leaving_ = false;
    const auto& entry = texts[static_cast<unsigned>(id)];
    hint_.title = entry.title;
    hint_.detail = entry.detail;
    hint_.topic = id;
    if (id == Id::twilight || id == Id::midnight) {
        const auto& zone = zone_parameters(id == Id::twilight ? Zone::twilight : Zone::midnight);
        hint_.title = zone.name;
        hint_.detail = zone.description;
    }
}

void Guide::update(const Simulation& run, float seconds, bool playing) {
    if (!enabled_) return;
    if (!baseline_) {
        baseline_ = true;
        start_ = run.school_center();
        growth_ = run.growth();
        breeding_ = run.breeding();
        level_ = run.level();
        moved_ = ate_ = fed_after_ = false;
        playing_time_ = 0;
        level_alpha_ = 0;
        hint_.alpha = 0;
    }
    if (playing && !run.game_over()) {
        playing_time_ += seconds;
        quiet_ = std::max(0.0F, quiet_ - seconds);
    }
    const auto center = run.school_center();
    if (length_squared(center - start_) > 160.0 * 160.0) moved_ = true;
    if (run.growth() > growth_ || run.breeding() > breeding_ || run.level() > level_) ate_ = true;
    const bool leveled = run.level() > level_;
    growth_ = run.growth();
    breeding_ = run.breeding();
    level_ = run.level();
    const auto zone = zone_at(run.world().depth_at(center));

    if (active_ != none && playing) {
        age_ += seconds;
        bool done = age_ > limit_;
        switch (static_cast<Id>(active_)) {
        case Id::move: done = done || moved_; break;
        case Id::eat: done = done || ate_; break;
        case Id::danger: done = done || run.sprinting(); break;
        case Id::grow: done = done || leveled; break;
        case Id::deeper: done = done || zone != Zone::sunlight; break;
        default: break;
        }
        // A new zone outranks whatever is still on screen.
        const auto current = static_cast<Id>(active_);
        if ((zone == Zone::twilight && !seen(Id::twilight) && current != Id::twilight) ||
            (zone == Zone::midnight && !seen(Id::midnight) && current != Id::midnight)) {
            done = true;
        }
        if (done) leaving_ = true;
    }
    // Menus hide the panel without consuming it: pause fades it, resuming brings it back.
    const bool show = active_ != none && playing && !leaving_ && !run.game_over();
    const float target = show ? 1.0F : 0.0F;
    const float rate = show ? 2.8F : 2.2F;
    level_alpha_ += std::clamp(target - level_alpha_, -rate * seconds, rate * seconds);
    hint_.alpha = smooth_step(level_alpha_);
    if (leaving_ && level_alpha_ <= 0.001F) {
        active_ = none;
        quiet_ = 2.2F;
    }
    if (!playing || active_ != none || run.game_over()) return;

    // Priorities: a new zone (no pause), then the goal, a nearby threat, then the early-game lessons in order.
    if (zone == Zone::twilight && !seen(Id::twilight)) return begin(Id::twilight, 5.5F);
    if (zone == Zone::midnight && !seen(Id::midnight)) return begin(Id::midnight, 6.0F);
    if (quiet_ > 0) return;
    if (run.level() + 1 >= Simulation::max_level && !seen(Id::goal)) return begin(Id::goal, 9.0F);
    if (playing_time_ > 5.0F && !seen(Id::danger)) {
        for (const auto& fish : run.world().agents) {
            if (fish.player() || fish.camouflaged) continue;
            if (food_relation(run.body_size(), fish.size()) != FoodRelation::danger) continue;
            if (length_squared(fish.position - center) < 380.0 * 380.0) return begin(Id::danger, 8.0F);
        }
    }
    if (!seen(Id::move) && playing_time_ > 1.2F) return begin(Id::move, 8.0F);
    if (!seen(Id::eat) && (moved_ || playing_time_ > 9.0F) && !ate_) return begin(Id::eat, 9.0F);
    if (!seen(Id::grow) && ate_ && run.level() == 1 && playing_time_ > 4.0F) return begin(Id::grow, 7.0F);
    if (!seen(Id::deeper) && run.level() >= 2 && zone == Zone::sunlight) return begin(Id::deeper, 9.0F);
}

}  // namespace abyss
