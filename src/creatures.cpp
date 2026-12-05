#include "creatures.hpp"

#include <algorithm>
#include <cmath>

namespace abyss {
namespace {

enum class Form { fish, shrimp, puffer, jelly, squid, angler, eel, octopus, leviathan };
struct Profile {
    float back, front, top, bottom, shoulder, nose, tail, fork, fin;
    unsigned lights;
    Form form = Form::fish;
};

// Dimensions are in body-size units. The silhouette is independent of collision geometry.
constexpr std::array profiles{
    Profile{.82F, 1.03F, .56F, .47F, .18F, .37F, 1.60F, .55F, .77F, 3},
    Profile{.84F, 1.05F, .32F, .29F, .06F, .18F, 1.61F, .37F, .49F, 0},
    Profile{.96F, .68F, .49F, .25F, .32F, .40F, 1.49F, .20F, .00F, 0, Form::shrimp},
    Profile{.82F, .96F, .82F, .80F, .10F, .56F, 1.32F, .26F, .00F, 0, Form::puffer},
    Profile{1.1F, 1.20F, .44F, .36F, .10F, .02F, 1.92F, .61F, .94F, 0},
    Profile{.91F, .85F, .42F, .49F, .17F, .36F, 1.53F, .39F, .58F, 5},
    Profile{.82F, .82F, .76F, .04F, .00F, .05F, .00F, .00F, .00F, 3, Form::jelly},
    Profile{1.10F, .75F, .43F, .40F, .03F, .34F, .00F, .00F, .68F, 2, Form::squid},
    Profile{1.24F, 1.15F, .32F, .26F, .18F, .08F, 1.95F, .42F, .54F, 0},
    Profile{.64F, .94F, .67F, .70F, .47F, .52F, 1.42F, .32F, .82F, 3, Form::angler},
    Profile{1.32F, .95F, .43F, .70F, .31F, .38F, .00F, .00F, .00F, 2, Form::eel},
    Profile{.70F, .80F, .91F, .29F, .03F, .20F, .00F, .00F, .00F, 4, Form::octopus},
    Profile{1.18F, 1.02F, .61F, .53F, .38F, .34F, 2.07F, .76F, .92F, 8, Form::leviathan},
};
static_assert(profiles.size() == static_cast<std::size_t>(Species::count));

const Profile& profile(Species species) { return profiles[static_cast<std::size_t>(species)]; }

struct PoseBrush {
    Vector2 origin;
    Vec2 forward, down;
    float size;
    float opacity;

    [[nodiscard]] Vector2 at(float x, float y) const {
        return {origin.x + (forward.x * x + down.x * y) * size,
                origin.y + (forward.y * x + down.y * y) * size};
    }
    void face(Vector2 a, Vector2 b, Vector2 c, Color color) const {
        // Keep the visible winding when a fish turns and the art is mirrored.
        if ((b.x - a.x) * (c.y - a.y) > (b.y - a.y) * (c.x - a.x)) std::swap(b, c);
        DrawTriangle(a, b, c, Fade(color, opacity));
    }
    void line(Vector2 a, Vector2 b, float width, Color color) const {
        DrawLineEx(a, b, std::max(.85F, width * size), Fade(color, opacity));
    }
    void dot(float x, float y, float radius, Color color) const {
        DrawCircleSector(at(x, y), std::max(.7F, radius * size), 0, 360, 10, Fade(color, opacity));
    }
};

void mantle(const PoseBrush& p, const Profile& f, Color upper, Color lower, float sway) {
    const std::array x{-f.back, -f.back * .71F, -f.back * .31F, f.shoulder,
                       f.front * .73F, f.front * .94F, f.front};
    const std::array top{.09F, .54F, .90F, 1.0F, .84F, f.nose + .12F, 0.0F};
    const std::array bottom{.08F, .43F, .76F, 1.0F, .83F, f.nose, 0.0F};
    for (std::size_t i = 1; i < x.size(); ++i) {
        const auto a = p.at(x[i - 1], i == 1 ? sway : 0.0F);
        const auto b = p.at(x[i], 0);
        const auto t1 = p.at(x[i - 1], -f.top * top[i - 1] + (i == 1 ? sway : 0.0F));
        const auto t2 = p.at(x[i], -f.top * top[i]);
        const auto b1 = p.at(x[i - 1], f.bottom * bottom[i - 1] + (i == 1 ? sway : 0.0F));
        const auto b2 = p.at(x[i], f.bottom * bottom[i]);
        p.face(a, t1, b, upper);
        p.face(t1, t2, b, upper);
        p.face(a, b1, b, lower);
        p.face(b1, b2, b, lower);
    }
}

void arms(const PoseBrush& p, Form form, float phase, Color tint) {
    const int count = form == Form::jelly ? 6 : form == Form::squid ? 5 : 8;
    for (int i = 0; i < count; ++i) {
        const float u = static_cast<float>(i) / (count - 1);
        const bool squid = form == Form::squid;
        const bool octopus = form == Form::octopus;
        Vector2 from = squid ? p.at(.50F, (u - .5F) * .55F) : p.at((u - .5F) * 1.3F, .04F);
        for (int step = 1; step <= 5; ++step) {
            const float t = step * .2F;
            const float wave = std::sin(phase + t * 5 + i * .81F) * t * .19F;
            const float spread = (u - .5F) * (1.3F + .9F * t);
            const auto to = squid
                ? p.at(.5F + t * (i % 2 == 0 ? .96F : 1.50F), (u - .5F) * (.55F + .70F * t) + wave)
                : p.at(spread + wave + (octopus ? .35F * t * t : 0), t * (1.05F + .45F * std::sin(u * 3.14F)));
            p.line(from, to, (octopus ? .19F : .10F) * (1.08F - t), tint);
            from = to;
        }
    }
}

void lights(const PoseBrush& p, const Profile& f, Color tint, bool active_lure) {
    const auto shine = ColorLerp(tint, RAYWHITE, .54F);
    if (f.form == Form::angler && active_lure) {
        DrawPoly(p.at(1.10F, -.83F), 4, std::max(2.0F, p.size * .09F), 0,
                 Fade(Color{227, 171, 245, 255}, p.opacity));
    }
    for (unsigned i = 0; i < f.lights; ++i) {
        const float x = -.49F + i * .98F / std::max(1u, f.lights - 1);
        const float y = f.form == Form::jelly ? -.18F - .20F * (1 - std::abs(x))
            : f.form == Form::octopus ? -.30F - .15F * (i % 2) : .14F + .07F * (i % 2);
        p.dot(x, y, f.form == Form::leviathan ? .048F + .026F * (i % 2) : .066F, shine);
    }
}

}  // namespace

bool luminous(Species species) noexcept { return species != Species::player && profile(species).lights != 0; }

void draw_creature(const Agent& fish, float time, Color tint, float opacity, float scale, bool glow_only,
                   float shade, Paint paint, float recolor) {
    if (const auto& art = creature_art(); art.has(fish.species)) {
        ArtStyle style;
        style.paint = glow_only ? Paint::emissive : paint;
        style.color = tint;
        style.recolor = recolor;
        style.shade = shade;
        style.opacity = opacity;
        style.scale = scale;
        art.draw(fish, time, style);
        return;
    }
    const auto& f = profile(fish.species);
    const float speed = std::min(1.0F, static_cast<float>(std::sqrt(length_squared(fish.velocity))) / 230.0F);
    const float phase = time * 6.3F + (fish.id % 41) * .67F;
    const float sway = std::sin(phase) * (.07F + .23F * speed);
    const Vec2 down = f.form == Form::jelly || f.form == Form::octopus
        ? Vec2{0, 1} : Vec2{-fish.facing.y, fish.facing.x} * (fish.facing.x < 0 ? -1.0F : 1.0F);
    const Vec2 forward = f.form == Form::jelly || f.form == Form::octopus ? Vec2{1, 0} : fish.facing;
    const PoseBrush p{{fish.position.x, fish.position.y}, forward, down, fish.body_size * scale, opacity};
    const bool active_lure = fish.attack.phase == AttackPhase::idle && fish.sated_ticks == 0;
    if (glow_only) {
        lights(p, f, tint, active_lure);
        return;
    }
    constexpr Color ink{7, 14, 31, 255};
    // Deep water turns bodies into dark silhouettes; lights and teeth keep the species tint.
    const Color body = ColorLerp(tint, Color{12, 24, 36, 255}, .86F * shade);
    const Color upper = ColorLerp(body, ink, .16F);
    const Color lower = ColorLerp(body, ink, .47F);
    const Color trim = ColorLerp(body, ink, .32F);

    if (f.tail > 0) {
        const auto root = p.at(-f.back * .72F, 0);
        const auto fork = p.at(-f.tail + .37F, sway);
        p.face(root, p.at(-f.tail, -f.fork + sway), fork, trim);
        p.face(root, p.at(-f.tail + .10F, f.fork + sway), fork, lower);
    }
    if (f.fin > 0) {
        p.face(p.at(-.65F, -.12F), p.at(-.45F, -f.fin), p.at(.31F, -.16F), trim);
        p.face(p.at(-.59F, .18F), p.at(-.62F, f.fin * .67F), p.at(.29F, .17F), lower);
    }
    switch (f.form) {
    case Form::jelly:
    case Form::squid:
    case Form::octopus:
        arms(p, f.form, phase, trim);
        break;
    case Form::eel: {
        auto last = p.at(-.50F, .17F);
        for (int i = 1; i <= 7; ++i) {
            const float t = i / 7.0F;
            const auto next = p.at(-.50F - 1.96F * t, .17F + std::sin(phase + 5 * t) * .37F * t);
            p.line(last, next, .38F * (1.10F - t), trim);
            last = next;
        }
        break;
    }
    case Form::puffer:
        for (unsigned i = 0; i < 8; ++i) {
            const float a = i * (2 * PI / 8) + .12F;
            const float x = std::cos(a), y = std::sin(a);
            p.face(p.at(.67F * x - .15F * y, .67F * y + .15F * x),
                   p.at(1.03F * x, 1.03F * y), p.at(.67F * x + .15F * y, .67F * y - .15F * x), trim);
        }
        break;
    case Form::angler:
        p.line(p.at(.12F, -.35F), p.at(.69F, -1.24F), .073F, tint);
        p.line(p.at(.69F, -1.24F), p.at(1.10F, -.83F), .065F, tint);
        break;
    case Form::leviathan:
        for (int i = 0; i < 3; ++i) {
            const float x = -.96F + i * .24F;
            p.face(p.at(x - .10F, -.23F), p.at(x - .12F, -.69F - i * .05F),
                   p.at(x + .24F, -.28F), trim);
        }
        break;
    default: break;
    }
    mantle(p, f, upper, lower, sway * .38F);

    if (p.size >= 5.0F) {
        if (f.form == Form::shrimp) {
            p.line(p.at(.40F, -.21F), p.at(1.65F, -.74F + sway), .10F, tint);
            p.line(p.at(.42F, -.08F), p.at(1.41F, -.13F - sway), .08F, tint);
            for (int i = 0; i < 3; ++i) {
                const float x = -.47F + .27F * i;
                p.line(p.at(x, -.28F), p.at(x - .12F, .24F + .09F * std::sin(phase + i)), .085F, ink);
            }
        }
        if (f.form == Form::angler || f.form == Form::eel || f.form == Form::leviathan) {
            p.face(p.at(f.front * .98F, .018F), p.at(.09F, .20F), p.at(f.front * .72F, .37F), ink);
            for (int i = 0; i < 4; ++i) {
                const float x = .33F + i * .14F;
                p.face(p.at(x, .15F - .03F * i), p.at(x + .07F, .21F - .02F * i),
                       p.at(x + .09F, .13F - .03F * i), tint);
            }
        }
        if (f.form != Form::jelly && shade < .5F) {
            p.dot(f.front * .60F, -.16F, .135F, ink);
            p.dot(f.front * .64F, -.19F, .051F, RAYWHITE);
        } else if (f.form != Form::jelly) {
            p.dot(f.front * .60F, -.16F, .075F, ink);
        }
        if (p.size >= 8.0F) lights(p, f, tint, active_lure);
    }
}

Vector2 creature_eye(const Agent& fish) {
    if (const auto eye = creature_art().eye(fish)) return *eye;
    const auto& f = profile(fish.species);
    if (f.form == Form::jelly) return {fish.position.x, fish.position.y};
    const bool upright = f.form == Form::octopus;
    const Vec2 down = upright ? Vec2{0, 1} : Vec2{-fish.facing.y, fish.facing.x} * (fish.facing.x < 0 ? -1.0F : 1.0F);
    const Vec2 forward = upright ? Vec2{1, 0} : fish.facing;
    const PoseBrush p{{fish.position.x, fish.position.y}, forward, down, fish.body_size, 1};
    return p.at(f.front * .60F, -.16F);
}

void draw_relation(const Agent& fish, FoodRelation relation, float time, float opacity, float ring_weight) {
    if (relation == FoodRelation::swallow) return;
    const auto pos = Vector2{fish.position.x, fish.position.y};
    const float radius = fish.size() * (fish.species == Species::leviathan ? 1.40F : 1.38F) + 3;
    const Color color = relation == FoodRelation::danger ? danger_light : swarm_light;
    if (fish.motion == Motion::hunting_player) {
        const float glow = .43F + .18F * std::sin(time * 9.0F + fish.id);
        DrawCircleGradient(static_cast<int>(pos.x), static_cast<int>(pos.y), radius * 1.8F,
                           Fade(danger_light, opacity * glow), Fade(danger_light, 0));
    }
    const float thickness = std::clamp(fish.body_size * .06F, 1.85F, 4.0F) * (.4F + .6F * ring_weight);
    opacity *= ring_weight;
    if (relation == FoodRelation::danger) {
        DrawRing(pos, radius, radius + thickness, 0, 360, 36, Fade(color, .86F * opacity));
    } else {
        for (int i = 0; i < 4; ++i) {
            DrawRing(pos, radius, radius + thickness, 45.0F + i * 90, 117.0F + i * 90,
                     9, Fade(color, .92F * opacity));
        }
    }
}

}  // namespace abyss
