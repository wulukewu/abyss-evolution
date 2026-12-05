#include "terrain.hpp"

#include "abyss/basin.hpp"
#include "prop_art.hpp"

#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace abyss {
namespace {

float smooth01(float lower, float upper, float value) {
    const float t = std::clamp((value - lower) / (upper - lower), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

float hash01(std::int32_t i, std::uint32_t seed) {
    auto h = static_cast<std::uint32_t>(i) * 0x9E3779B1u ^ seed * 0x85EBCA77u;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    return static_cast<float>(h & 0xFFFFFFu) / 16777215.0F;
}

/// Smooth value noise in [-1, 1] along one axis.
float noise(float t, std::uint32_t seed) {
    const float cell = std::floor(t);
    const auto i = static_cast<std::int32_t>(cell);
    const float f = t - cell;
    const float s = f * f * (3 - 2 * f);
    return 2 * (hash01(i, seed) + (hash01(i + 1, seed) - hash01(i, seed)) * s) - 1;
}

/// Natural wobble of the visible rock edge around the true boundary, in world units.
float rough(float t, std::uint32_t seed) {
    return 30 * noise(t / 210, seed) + 12 * noise(t / 61, seed + 7) + 4 * noise(t / 17, seed + 13);
}

Color mix(Color a, Color b, float t) { return ColorLerp(a, b, std::clamp(t, 0.0F, 1.0F)); }

Color scaled(Color c, float k) {
    return {static_cast<unsigned char>(c.r * k), static_cast<unsigned char>(c.g * k),
            static_cast<unsigned char>(c.b * k), c.a};
}

/// Maps world points to the current drawing space: out = offset + (w - centre) * scale.
struct Projection {
    Vector2 offset{0, 0};
    Vec2 centre{0, 0};
    float scale = 1;
    [[nodiscard]] Vector2 operator()(Vec2 w) const {
        return {offset.x + (w.x - centre.x) * scale, offset.y + (w.y - centre.y) * scale};
    }
};

void vertex(Vector2 p, Color c) {
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex2f(p.x, p.y);
}

/// One counter-clockwise (screen y down) triangle regardless of input order.
void triangle(Vector2 a, Color ca, Vector2 b, Color cb, Vector2 c, Color cc) {
    if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0) {
        std::swap(b, c);
        std::swap(cb, cc);
    }
    vertex(a, ca);
    vertex(b, cb);
    vertex(c, cc);
}

/// Edge points of one rock face plus the direction toward solid rock.
struct Face {
    std::vector<Vec2> edge;
    Vec2 into_rock;
};

/// Sample the visible rock faces that can touch a world rectangle.
std::array<Face, 3> faces(const World& world, Rectangle region, float step, std::uint32_t seed, float amp) {
    std::array<Face, 3> out{Face{{}, {-1, 0}}, Face{{}, {1, 0}}, Face{{}, {0, 1}}};
    // Walls continue above the surface line so no layer shows a horizontal cut there.
    const float y0 = region.y - step, y1 = std::min(world.size.y, region.y + region.height + step);
    const float right = region.x + region.width;
    if (y1 > y0) {
        for (float y = std::floor(y0 / step) * step; y <= y1 + step; y += step) {
            const float clamped = std::min(y, world.size.y);
            const auto span = basin_span(world, clamped);
            if (span.left > region.x - 80 * amp) out[0].edge.push_back({span.left + rough(clamped / amp, seed) * .6F * amp, clamped});
            if (span.right < right + 80 * amp) out[1].edge.push_back({span.right + rough(clamped / amp, seed + 31) * .6F * amp, clamped});
            if (clamped >= world.size.y) break;
        }
    }
    const auto bottom = basin_span(world, world.size.y);
    const float x0 = std::max(region.x - step, bottom.left - 400), x1 = std::min(right + step, bottom.right + 400);
    if (region.y + region.height > world.size.y * .9F && x1 > x0) {
        for (float x = std::floor(x0 / step) * step; x <= x1 + step; x += step) {
            out[2].edge.push_back({x, basin_floor(world, x) + rough(x / amp, seed + 59) * .8F * amp});
        }
    }
    // Tiny wall pieces whose whole run lies off-screen are dropped by the caller's range test.
    return out;
}

struct RockPaint {
    Color edge;       ///< Colour at the lit face.
    Color body;       ///< Colour deep inside the rock.
    Color rim;        ///< Highlight along upward-facing edges.
    float rim_width;  ///< Highlight thickness in drawing units.
    float depth_fade; ///< Rock body depth (drawing units) over which edge fades to body.
};

/// Fill the rock behind one face and stroke its lit rim.
void draw_face(const Face& face, const Projection& project, const RockPaint& paint, float far,
               const TerrainLight* light) {
    if (face.edge.size() < 2) return;
    rlBegin(RL_TRIANGLES);
    for (std::size_t i = 1; i < face.edge.size(); ++i) {
        const auto a = face.edge[i - 1], b = face.edge[i];
        const Vec2 band = face.into_rock * (paint.depth_fade / project.scale);
        const Vec2 deep = face.into_rock * far;
        const auto pa = project(a), pb = project(b);
        const auto ma = project(a + band), mb = project(b + band);
        const auto fa = project(a + deep), fb = project(b + deep);
        triangle(pa, paint.edge, pb, paint.edge, mb, paint.body);
        triangle(pa, paint.edge, mb, paint.body, ma, paint.body);
        triangle(ma, paint.body, mb, paint.body, fb, paint.body);
        triangle(ma, paint.body, fb, paint.body, fa, paint.body);
    }
    rlEnd();
    if (paint.rim.a == 0) return;
    for (std::size_t i = 1; i < face.edge.size(); ++i) {
        const auto a = face.edge[i - 1], b = face.edge[i];
        Vec2 d = b - a;
        const float length = std::sqrt(static_cast<float>(length_squared(d)));
        if (length <= 0) continue;
        d = d * (1 / length);
        // Normal toward open water (away from the rock); upward-facing edges catch light from above.
        Vec2 n{-d.y, d.x};
        if (n.x * face.into_rock.x + n.y * face.into_rock.y > 0) n = n * -1.0F;
        float lit = .18F + .82F * std::clamp(-n.y, 0.0F, 1.0F);
        if (light && light->darkness > 0) {
            const auto mid = (a + b) * .5F;
            const auto distance = static_cast<float>(length_squared(mid - light->center));
            lit *= 1 - light->darkness * .85F * smooth01(light->range * light->range * .35F,
                                                         light->range * light->range * 1.6F, distance);
        }
        if (lit < .03F) continue;
        DrawLineEx(project(a), project(b), paint.rim_width, Fade(paint.rim, lit * paint.rim.a / 255.0F));
    }
}

/// Rock colours by depth of the camera: teal cliffs in daylight, near black in the midnight zone.
Color by_depth(float depth, Color sun, Color dusk, Color night) {
    return mix(mix(sun, dusk, smooth01(.12F, .42F, depth)), night, smooth01(.45F, .72F, depth));
}

void draw_layer_props(const World& world, const Projection& project, Rectangle region, float layer, Color tint) {
    const auto& art = prop_art();
    if (!art.has(Prop::pillar_a)) return;
    const auto bottom = basin_span(world, world.size.y);
    if (region.y + region.height < world.size.y * .78F) return;
    constexpr std::array pillars{Prop::pillar_a, Prop::pillar_c, Prop::pillar_b};
    const float spacing = 760;
    const int first = static_cast<int>(std::floor(std::max(region.x, bottom.left - 2000) / spacing)) - 1;
    const int last = static_cast<int>(std::ceil(std::min(region.x + region.width, bottom.right + 2000) / spacing)) + 1;
    PropStyle style;
    style.tint = tint;
    style.tint_amount = .86F;
    for (int i = first; i <= last; ++i) {
        const auto seed = static_cast<std::uint32_t>(layer * 1000);
        if (hash01(i, seed + 3) < .30F) continue;
        const auto prop = pillars[static_cast<std::size_t>(hash01(i, seed + 5) * 2.999F)];
        const float x = i * spacing + (hash01(i, seed + 7) - .5F) * 420;
        // Stand on the floor, or on the funnel wall where the floor does not reach.
        const auto span = basin_span(world, world.size.y * .9F);
        float base = basin_floor(world, x);
        if (x < span.left || x > span.right) base = world.size.y * (.80F + .1F * hash01(i, seed + 11));
        const float height = (prop == Prop::pillar_b ? 520.0F : 900.0F) * (.6F + .7F * hash01(i, seed + 13));
        style.mirror = hash01(i, seed + 17) > .5F;
        const auto foot = project({x, base + 60});
        art.draw(prop, foot, height / art.aspect(prop) * project.scale, style);
    }
}

}  // namespace

bool draw_terrain_backdrop(const World& world, Rectangle view, Vector2 size) {
    if (!world.basin) return false;
    const float zoom = size.x / view.width;
    const Vec2 centre{view.x + view.width * .5F, view.y + view.height * .5F};
    const float depth = centre.y / world.size.y;
    struct Layer { float parallax; Color sun, dusk, night; std::uint32_t seed; };
    // Far to near; colours stay close to the water so distance reads as fog.
    constexpr std::array layers{
        Layer{.34F, {34, 106, 116, 255}, {22, 44, 74, 255}, {16, 42, 52, 255}, 101},
        Layer{.58F, {26, 86, 98, 255}, {15, 33, 58, 255}, {10, 28, 37, 255}, 202},
    };
    for (const auto& layer : layers) {
        const float scale = zoom * layer.parallax;
        const Projection project{{size.x * .5F, size.y * .5F}, centre, scale};
        // World region that this layer's projection maps onto the screen.
        const Rectangle region{centre.x - size.x * .5F / scale, centre.y - size.y * .5F / scale, size.x / scale,
                               size.y / scale};
        const Color edge = by_depth(depth, layer.sun, layer.dusk, layer.night);
        const RockPaint paint{edge, scaled(edge, .82F), scaled(edge, 1.45F), 2.0F, 40};
        // Far layers get proportionally larger wobble so they do not look ruler-straight when shrunk.
        for (const auto& face : faces(world, region, 18 / scale, layer.seed, 1 / layer.parallax)) {
            draw_face(face, project, paint, 9000, nullptr);
        }
        draw_layer_props(world, project, region, layer.parallax, edge);
    }
    return true;
}

bool draw_terrain(const World& world, Rectangle view, const TerrainLight& light, float time) {
    (void)time;
    if (!world.basin) return false;
    const float depth = (view.y + view.height * .5F) / world.size.y;
    // Near rock is darker than the water at every depth, with a cool lit rim along its crest.
    const Color edge = by_depth(depth, {18, 56, 66, 255}, {9, 22, 36, 255}, {9, 22, 29, 255});
    const RockPaint paint{edge, scaled(edge, .30F), by_depth(depth, {110, 186, 184, 255}, {66, 116, 138, 255},
                                                             {70, 132, 140, 255}),
                          5.0F, 110};
    const Projection identity{};
    const float step = std::max(24.0F, view.width / 70);
    for (const auto& face : faces(world, view, step, 7, 1)) draw_face(face, identity, paint, 9000, &light);
    return true;
}

}  // namespace abyss
