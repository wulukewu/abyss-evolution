/**
 * @file hit_particles.hpp
 * @brief Presentation-only burst of ember flecks and bubbles where a fish takes a hit.
 *
 * The simulation publishes bite events only for the last step and the feedback journal only records bites by
 * the player, so hits are detected here by diffing agent state between two rendered frames: an NPC whose
 * Agent::wild_health dropped, or any fish that disappeared (a kill or a lost school member), produces one
 * burst at its last known position. Detection reads the Simulation but never writes it. Each burst is a
 * deterministic function of (victim id, tick), particles live in a fixed ring of capacity pool_size and are
 * advanced purely by presentation time, so nothing here can influence gameplay or replays.
 */

#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace abyss {

/// Small pool of short-lived hit particles plus the frame-to-frame diff that spawns them.
class HitParticles {
public:
    /// Maximum live particles; the oldest are overwritten first.
    static constexpr std::size_t pool_size = 256;

    /**
     * @brief Compare the current agents with the previous call and spawn bursts for new hits.
     * @param run  Simulation snapshot to read (never modified).
     * @param time Presentation seconds stamped on new particles.
     * @param view World rectangle; hits outside it are ignored so off-screen fights cannot evict visible particles.
     */
    void observe(const Simulation& run, float time, Rectangle view) {
        const auto tick = run.tick();
        const auto& agents = run.world().agents;
        const bool ordered = std::ranges::adjacent_find(agents, [](const Agent& a, const Agent& b) {
                                 return a.id >= b.id;
                             }) == agents.end();
        if (!ordered || tick < last_tick_ || tick - last_tick_ > 600) {
            // New run, rewind or a long gap (menu, pause): do not report the difference as hits.
            particles_ = {};
            used_ = 0;
            seen_.clear();
            for (const auto& fish : agents) seen_.push_back(snapshot(fish));
            last_tick_ = tick;
            return;
        }
        std::vector<Seen> next;
        next.reserve(agents.size());
        std::size_t s = 0;
        unsigned bursts = 0;
        const auto burst = [&](const Seen& victim) {
            if (bursts >= max_bursts_per_frame) return;
            if (victim.x < view.x - 40 || victim.x > view.x + view.width + 40 || victim.y < view.y - 40 ||
                victim.y > view.y + view.height + 40) {
                return;
            }
            ++bursts;
            spawn(victim, tick, time);
        };
        for (const auto& fish : agents) {
            while (s < seen_.size() && seen_[s].id < fish.id) burst(seen_[s++]);  // vanished: killed or eaten
            if (s < seen_.size() && seen_[s].id == fish.id) {
                if (fish.wild_health && seen_[s].health > *fish.wild_health + 1e-4F) burst(seen_[s]);
                ++s;
            }
            next.push_back(snapshot(fish));
        }
        while (s < seen_.size()) burst(seen_[s++]);
        seen_ = std::move(next);
        last_tick_ = tick;
    }

    /**
     * @brief Draw all live particles in world space (colour pass only; they emit no light).
     * @param time Presentation seconds matching the value given to observe().
     */
    void draw(float time) const {
        for (std::size_t i = 0; i < std::min(used_, pool_size); ++i) {
            const auto& p = particles_[i];
            const float t = (time - p.born) / p.life;
            if (t < 0 || t >= 1) continue;
            const float travel = p.speed * p.life * (1 - (1 - t) * (1 - t));  // decelerating outward drift
            const Vector2 at{p.x + p.dx * travel, p.y + p.dy * travel + (p.bubble ? -14.0F * t * p.life : 0.0F)};
            const float fade = (1 - t) * p.strength;
            if (p.bubble) {
                DrawCircleLines(static_cast<int>(at.x), static_cast<int>(at.y), p.size, Fade(Color{176, 214, 228, 255}, .55F * fade));
            } else {
                DrawPoly(at, 3, p.size * (1 - .4F * t), p.spin + t * 220,
                         Fade(Color{p.hot ? static_cast<unsigned char>(214) : static_cast<unsigned char>(150), p.hot ? static_cast<unsigned char>(74) : static_cast<unsigned char>(22), p.hot ? static_cast<unsigned char>(36) : static_cast<unsigned char>(30), 255}, .8F * fade));
            }
        }
    }

private:
    static constexpr unsigned max_bursts_per_frame = 8;
    struct Seen {
        AgentId id = 0;
        float health = 1e9F;   ///< Wild health, huge when the fish has none (school members).
        float x = 0, y = 0, size = 8;
        bool school = false;
    };
    struct Particle {
        float x = 0, y = 0, dx = 0, dy = 0, speed = 0, size = 1, spin = 0, born = 0, life = .4F, strength = 1;
        bool bubble = false, hot = false;
    };
    static Seen snapshot(const Agent& fish) {
        return {fish.id, fish.wild_health.value_or(1e9F), fish.position.x, fish.position.y, fish.body_size, fish.player()};
    }
    /// SplitMix64 step: a deterministic hash stream seeded from (id, tick).
    static std::uint64_t mix(std::uint64_t& state) {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    static float unit(std::uint64_t& state) { return static_cast<float>(mix(state) >> 40) / 16777216.0F; }

    void spawn(const Seen& victim, std::uint64_t tick, float time) {
        std::uint64_t state = victim.id * 0xD6E8FEB86659FD93ULL ^ (tick * 0x9E3779B97F4A7C15ULL);
        const unsigned embers = 4 + static_cast<unsigned>(mix(state) % 5);  // 4..8
        const unsigned bubbles = victim.school ? 3 : 2;                     // 6..11 particles in total
        const float strength = victim.school ? 1.0F : .55F;
        const float reach = std::clamp(victim.size * .9F, 9.0F, 30.0F);
        for (unsigned i = 0; i < embers + bubbles; ++i) {
            Particle p;
            const float angle = unit(state) * 6.2831853F;
            p.x = victim.x + std::cos(angle) * victim.size * .2F;
            p.y = victim.y + std::sin(angle) * victim.size * .2F;
            p.dx = std::cos(angle);
            p.dy = std::sin(angle);
            p.bubble = i >= embers;
            p.life = .3F + .3F * unit(state);
            p.speed = (p.bubble ? .45F : 1.0F) * reach * (.7F + .6F * unit(state)) / p.life * .5F;
            p.size = p.bubble ? 1.6F + 1.4F * unit(state) : 1.5F + 1.5F * unit(state);
            p.spin = unit(state) * 360.0F;
            p.hot = unit(state) < .35F;
            p.strength = strength;
            p.born = time;
            particles_[used_ % pool_size] = p;
            ++used_;
        }
    }

    std::array<Particle, pool_size> particles_{};
    std::size_t used_ = 0;       ///< Particles spawned so far; the ring index is used_ % pool_size.
    std::vector<Seen> seen_;     ///< Agents of the previous observed frame, ascending by id.
    std::uint64_t last_tick_ = 0;
};

}  // namespace abyss
