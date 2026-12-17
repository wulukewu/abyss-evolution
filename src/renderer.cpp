#include "renderer.hpp"

#include "creatures.hpp"
#include "landmarks.hpp"
#include "prop_art.hpp"
#include "terrain.hpp"

#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <cstdio>
#include <limits>
#include <optional>
#include <vector>

namespace abyss {
namespace {

constexpr Color sea_light{24, 86, 101, 255};
constexpr Color sea_twilight{18, 39, 72, 255};
constexpr Color sea_midnight{10, 26, 38, 255};
constexpr Color plankton{249, 218, 144, 255};
constexpr Color frenzy_light{255, 182, 91, 255};
constexpr Color violet = ui_palette::accent;
constexpr std::array species_tints{
    school_light, prey_light, Color{202, 156, 114, 255}, Color{205, 177, 111, 255},
    Color{229, 142, 135, 255}, Color{103, 209, 220, 255}, Color{208, 164, 245, 255},
    Color{170, 143, 235, 255}, Color{121, 175, 213, 255}, Color{189, 147, 228, 255},
    Color{129, 194, 204, 255}, Color{185, 144, 218, 255}, Color{174, 151, 237, 255},
};
static_assert(species_tints.size() == static_cast<std::size_t>(Species::count));

Vector2 point(Vec2 position) { return {position.x, position.y}; }

Rectangle camera_view(Camera2D camera, Vector2 size) {
    const Vector2 corner = GetScreenToWorld2D({0, 0}, camera);
    return {corner.x, corner.y, size.x / camera.zoom, size.y / camera.zoom};
}

float smooth(float lower, float upper, float value) {
    const auto t = std::clamp((value - lower) / (upper - lower), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

struct WaterLight {
    Vec2 center;
    float darkness;
    float range;

    [[nodiscard]] float visibility(Vec2 position) const {
        if (darkness == 0) return 1;
        const auto distance = static_cast<float>(length_squared(position - center));
        return 1 - darkness * smooth(range * range * .45F, range * range, distance);
    }
};

/// Soft slanted beams from the surface. `sunlit` (0..1) strengthens them in the shallows and adds a
/// thinner second beam between the wide ones.
void draw_light_shafts(float surface, float sunlit, float world_x, float time, Vector2 size) {
    constexpr float spacing = 470;
    const float drift = std::fmod(world_x * .27F, spacing);
    const auto vertex = [](float x, float y, unsigned char alpha) {
        rlColor4ub(164, 239, 223, alpha);
        rlVertex2f(x, y);
    };
    rlBegin(RL_TRIANGLES);
    for (int i = -static_cast<int>(size.y / spacing) - 2; i < size.x / spacing + 2; ++i) {
        const float x = i * spacing - drift + 12 * std::sin(time * .28F + i * .3F);
        const float y = size.y * (.72F + .09F * (i & 3));
        const float width = 70 + 14 * (i & 3);
        const auto alpha = static_cast<unsigned char>(std::min(255.0F, 64 * surface * (1 + .40F * sunlit)));
        const float end = x + y * .40F;
        if (sunlit > 0) {
            const float thin = x + spacing * (.42F + .06F * (i & 1)), narrow = width * .30F;
            const float reach = y * .82F, foot = thin + reach * .40F;
            const auto faint = static_cast<unsigned char>(alpha * .55F * sunlit);
            vertex(thin - narrow, 0, 0); vertex(foot - narrow * 1.3F, reach, 0); vertex(thin, 0, faint);
            vertex(thin, 0, faint); vertex(foot - narrow * 1.3F, reach, 0); vertex(foot, reach, 0);
            vertex(thin, 0, faint); vertex(foot, reach, 0); vertex(thin + narrow, 0, 0);
            vertex(thin + narrow, 0, 0); vertex(foot, reach, 0); vertex(foot + narrow * 1.3F, reach, 0);
        }
        vertex(x - width, 0, 0);
        vertex(end - width * 1.3F, y, 0);
        vertex(x, 0, alpha);
        vertex(x, 0, alpha);
        vertex(end - width * 1.3F, y, 0);
        vertex(end, y, 0);
        vertex(x, 0, alpha);
        vertex(end, y, 0);
        vertex(x + width, 0, 0);
        vertex(x + width, 0, 0);
        vertex(end, y, 0);
        vertex(end + width * 1.3F, y, 0);
    }
    rlEnd();
}

struct BackdropLayer { float parallax, spacing, height; Color body, edge; };
using Layer = BackdropLayer;

/// Traced-prop version of the deep backdrop: a far ridge, three layers of rock pillars and seabed
/// strips, fogged toward the water with distance. Returns false when the props are unavailable.
template <std::size_t N>
bool draw_traced_backdrop(Rectangle view, const std::array<Layer, N>& layers, float presence, float rise,
                          Vector2 size) {
    const auto& art = prop_art();
    if (!art.has(Prop::pillar_a) || !art.has(Prop::seabed)) return false;
    const float zoom = size.x / view.width;
    if (art.has(Prop::far_ridge)) {
        PropStyle ridge;
        ridge.silhouette = true;
        ridge.tint = {20, 52, 62, 255};
        ridge.alpha = presence * .85F;
        const float width = 1500, scroll = std::fmod(view.x * zoom * .05F, width);
        for (float x = -scroll - width * .5F; x < size.x + width; x += width) {
            art.draw(Prop::far_ridge, {x, size.y * (.86F - .10F * rise)}, width, ridge);
        }
    }
    constexpr std::array pillars{Prop::pillar_a, Prop::pillar_c, Prop::pillar_b};
    for (std::size_t l = 0; l < N; ++l) {
        const auto& layer = layers[l];
        PropStyle style;
        style.alpha = presence;
        // Far: flat fog silhouette. Mid: fogged colours. Near: dark, keeping only the lit edges.
        style.silhouette = l == 0;
        style.tint = l == 2 ? Color{4, 11, 17, 255} : layer.body;
        style.tint_amount = l == 0 ? 1.0F : l == 1 ? .82F : .80F;
        const float scroll = view.x * zoom * layer.parallax;
        const int first = static_cast<int>(std::floor(scroll / layer.spacing)) - 1;
        for (int i = first; i * layer.spacing - scroll < size.x + layer.spacing; ++i) {
            const auto hash = static_cast<std::uint32_t>(i * 2654435761u ^ (l + 1) * 40503u);
            if ((hash >> 3) % 5 == 0) continue;
            const auto prop = pillars[(hash >> 9) % pillars.size()];
            const float x = i * layer.spacing - scroll + static_cast<float>(hash % 120) - 60.0F;
            float height = size.y * layer.height * rise * (.45F + static_cast<float>((hash >> 13) % 55) / 100.0F);
            if (prop == Prop::pillar_b) height *= .55F;
            style.mirror = (hash >> 21) & 1U;
            art.draw(prop, {x, size.y + 6}, height / art.aspect(prop), style);
        }
        const float strip = 560.0F * (1 + .35F * l);
        const float offset = std::fmod(scroll, strip);
        for (float x = -offset; x < size.x + strip; x += strip) {
            style.mirror = static_cast<int>((x + offset) / strip + l) % 2 == 1;
            art.draw(Prop::seabed, {x + strip * .5F, size.y + 10}, strip * 1.04F, style);
        }
        const Color fog{18, 54, 64, 255};
        DrawRectangleGradientV(0, static_cast<int>(size.y * .35F), static_cast<int>(size.x),
                               static_cast<int>(size.y * .65F + 1), Fade(fog, 0),
                               Fade(fog, presence * (l == 0 ? .36F : l == 1 ? .22F : .06F)));
    }
    return true;
}

/// Distant rock pillars in screen space: three parallax layers that rise into view
/// as the school nears the floor, fading into fog (docs/ART_DIRECTION.md section 5).
void draw_backdrop(Rectangle view, float depth, Vector2 size) {
    const float presence = smooth(.50F, .64F, depth);
    if (presence <= 0) return;
    const float rise = .35F + .65F * smooth(.60F, .97F, depth);
    const float zoom = size.x / view.width;
    constexpr std::array layers{
        // Far layers sit close to the water colour; the nearest is a pure dark silhouette.
        Layer{.10F, 250, .92F, {22, 56, 68, 255}, {30, 70, 80, 255}},
        Layer{.22F, 360, .74F, {13, 36, 48, 255}, {20, 50, 60, 255}},
        Layer{.38F, 520, .52F, {4, 11, 17, 255}, {4, 11, 17, 255}},
    };
    if (draw_traced_backdrop(view, layers, presence, rise, size)) return;
    for (std::size_t l = 0; l < layers.size(); ++l) {
        const auto& layer = layers[l];
        const Color body = Fade(layer.body, presence), edge = Fade(layer.edge, presence);
        const float scroll = view.x * zoom * layer.parallax;
        const float base = size.y + 8;
        // Uneven seabed ridge joining the column feet.
        const float ridge = size.y * (.05F + .03F * l) * rise;
        DrawRectangleRec({0, base - ridge, size.x, ridge + 2}, body);
        const int first = static_cast<int>(std::floor(scroll / layer.spacing)) - 1;
        for (int i = first; i * layer.spacing - scroll < size.x + layer.spacing; ++i) {
            const auto hash = static_cast<std::uint32_t>(i * 2654435761u ^ (l + 1) * 40503u);
            const auto pick = [hash](int shift, int range) { return static_cast<float>((hash >> shift) % range); };
            if (pick(3, 5) == 0) continue;  // gaps keep the skyline irregular
            const float x = i * layer.spacing - scroll + pick(0, 120) - 60.0F;
            const float width = layer.spacing * (.26F + pick(7, 26) / 100.0F);
            const float height = size.y * layer.height * rise * (.45F + pick(13, 55) / 100.0F);
            const float lean = 18.0F * (pick(17, 11) / 5.0F - 1);
            constexpr int segments = 6;
            std::array<Vector2, segments + 1> left{}, right{};
            for (int k = 0; k <= segments; ++k) {
                const float t = static_cast<float>(k) / segments;
                const float jag = (pick((k * 5 + 2) % 24, 9) - 4) * width * .025F;
                const float half = width * (.5F - .20F * t) + jag;
                const float c = x + lean * t;
                left[k] = {c - half, base - height * t};
                right[k] = {c + half + (pick((k * 7 + 1) % 24, 7) - 3) * width * .02F, base - height * t};
            }
            // Broken top: one shoulder higher than the other.
            right[segments].y -= width * (.10F + pick(21, 20) / 100.0F);
            for (int k = 0; k < segments; ++k) {
                DrawTriangle(left[k], right[k], right[k + 1], body);
                DrawTriangle(left[k], right[k + 1], left[k + 1], body);
                // Lit left face: light comes from above.
                const Vector2 inner0{left[k].x + (right[k].x - left[k].x) * .28F, left[k].y};
                const Vector2 inner1{left[k + 1].x + (right[k + 1].x - left[k + 1].x) * .28F, left[k + 1].y};
                DrawTriangle(left[k], inner0, inner1, edge);
                DrawTriangle(left[k], inner1, left[k + 1], edge);
            }
            const Vector2 peak{(left[segments].x + right[segments].x) * .5F, left[segments].y - width * .06F};
            DrawTriangle(left[segments], right[segments], peak, body);
            // Thin cool rim where light from above catches the top and upper-left edge.
            const Color rim = Fade(Color{86, 150, 156, 255}, presence * (l == 2 ? .55F : .30F));
            DrawLineEx(left[segments], peak, 2.2F, rim);
            DrawLineEx(peak, right[segments], 1.6F, Fade(rim, .6F));
            for (int k = segments - 2; k < segments; ++k) DrawLineEx(left[k], left[k + 1], 1.8F, Fade(rim, .7F));
        }
        // Fog between layers keeps the far ones pale and the near ones dark.
        const Color fog{18, 54, 64, 255};
        DrawRectangleGradientV(0, static_cast<int>(size.y * .35F), static_cast<int>(size.x),
                               static_cast<int>(size.y * .65F + 1), Fade(fog, 0),
                               Fade(fog, presence * (l == 0 ? .55F : l == 1 ? .38F : .12F)));
    }
}

void draw_water(const World& world, Rectangle view, Camera2D camera, const WaterLight& light, float time,
                Vector2 size) {
    const auto sample = [&](float y) {
        const float depth = (view.y + y * view.height / size.y) / world.size.y;
        auto color = ColorLerp(sea_light, sea_twilight, smooth(.04F, .31F, depth));
        color = ColorLerp(color, Color{14, 20, 47, 255}, smooth(.32F, .58F, depth));
        color = ColorLerp(color, Color{7, 30, 53, 255}, .25F * y / size.y);
        return ColorLerp(color, sea_midnight, light.darkness);
    };
    for (float y = 0; y < size.y; y += 30) {
        const float height = std::min(30.0F, size.y - y);
        const auto top = sample(y), bottom = sample(y + height);
        DrawRectangleGradientEx({0, y, size.x, height}, top, bottom, bottom, top);
    }
    // Shafts fade through the upper twilight so deeper water still feels lit from above.
    const float depth = light.center.y / world.size.y;
    const float surface = 1 - smooth(0, .46F, depth);
    // A faint memory of daylight still reaches the deep (as in the target art).
    const float shafts = std::max(surface * .8F, .42F * smooth(.52F, .66F, depth));
    if (!draw_terrain_backdrop(world, view, size)) draw_backdrop(view, depth, size);
    // Drawn over the far rock layers so the beams stay visible in front of the distant scenery.
    if (shafts > 0) draw_light_shafts(shafts, 1 - smooth(.12F, .30F, depth), view.x, time, size);
    if (light.darkness > 0) {
        const auto center = GetWorldToScreen2D(point(light.center), camera);
        constexpr Color halo{53, 123, 138, 255};
        DrawCircleGradient(static_cast<int>(center.x), static_cast<int>(center.y), light.range * camera.zoom,
                           Fade(halo, light.darkness * .54F), Fade(halo, 0));
    }
}

void draw_water_marks(Rectangle view, const WaterLight& light, float time) {
    for (const int spacing : {63, 136}) {
        const float parallax = spacing == 63 ? .55F : .84F;
        const int first_row = static_cast<int>(std::floor(view.y * parallax / spacing)) - 1;
        const int first_col = static_cast<int>(std::floor(view.x * parallax / spacing)) - 1;
        for (int row = first_row; row <= first_row + view.height / spacing + 3; ++row) {
            for (int col = first_col; col <= first_col + view.width / spacing + 3; ++col) {
                const auto hash = static_cast<std::uint32_t>(row) * 73856093u ^
                                  static_cast<std::uint32_t>(col) * 19349663u;
                const Vec2 p{view.x * (1 - parallax) + col * spacing + hash % spacing,
                    view.y * (1 - parallax) + row * spacing + (hash >> 8) % spacing + 6 * std::sin(time + hash % 37)};
                const float amount = light.visibility(p) * (spacing == 63 ? .19F : .27F);
                if (amount < .02F) continue;
                DrawCircleSector(point(p), spacing == 63 ? .90F : 1.45F, 0, 360, 8,
                                 Fade(Color{145, 195, 221, 255}, amount));
            }
        }
    }
}

/// Surface wave height shared by the sea surface and the haze that softens rock crossing it.
float surface_wave(float x, float time) {
    return 9.0F * std::sin(x * .011F + time * 1.3F) + 5.0F * std::sin(x * .027F - time * 2.1F) +
           2.5F * std::sin(x * .061F + time * 3.4F);
}

/// Sky heights (world units above the still waterline) of the gradient stops.
constexpr float sky_mid_height = 90, sky_high_height = 270;
/// Hazy daylight at the waterline, darkening upward.
constexpr Color sky_low{136, 190, 189, 255}, sky_mid{98, 156, 168, 255}, sky_high{52, 103, 127, 255};

/// One vertical strip of sky from the wave line (`ya`, `yb`) up to `top`, with per-stop opacity.
/// Call between rlBegin(RL_TRIANGLES) and rlEnd().
void sky_strip(float x, float step, float ya, float yb, float top, float low, float mid, float high) {
    const auto vertex = [](float vx, float vy, Color c) { rlColor4ub(c.r, c.g, c.b, c.a); rlVertex2f(vx, vy); };
    const auto band = [&](float upper, Color upper_color, float lower_a, float lower_b, Color lower_color) {
        vertex(x, upper, upper_color); vertex(x, lower_a, lower_color); vertex(x + step, lower_b, lower_color);
        vertex(x, upper, upper_color); vertex(x + step, lower_b, lower_color); vertex(x + step, upper, upper_color);
    };
    const float mid_y = -sky_mid_height, high_y = -sky_high_height;
    band(mid_y, Fade(sky_mid, mid), ya, yb, Fade(sky_low, low));
    band(high_y, Fade(sky_high, high), mid_y, mid_y, Fade(sky_mid, mid));
    if (top < high_y) band(top, Fade(sky_high, high), high_y, high_y, Fade(sky_high, high));
}

/// The sea surface seen from just below: hazy daylight above the waterline, a moving wave line
/// with a bright crest, and a glow that fades a few hundred units down into the water.
void draw_surface(Rectangle view, float time) {
    constexpr Color crest{226, 250, 244, 255}, glow{170, 232, 226, 255};
    const float left = view.x - 40, right = view.x + view.width + 40;
    const auto wave = [time](float x) { return surface_wave(x, time); };
    // Light coming through the surface, fading with depth (starts above the lowest trough).
    DrawRectangleGradientV(static_cast<int>(left), -20, static_cast<int>(right - left), 380, Fade(glow, .42F),
                           Fade(glow, 0));
    // Daylight above the water only, down to the moving wave line, then the bright crest along it.
    constexpr float step = 14;
    const float top = view.y - 40;
    Vector2 previous{left, wave(left)};
    for (float x = left + step; x <= right + step; x += step) {
        const Vector2 next{x, wave(x)};
        rlBegin(RL_TRIANGLES);
        sky_strip(previous.x, step, previous.y, next.y, top, 1, 1, 1);
        rlEnd();
        DrawLineEx(previous, next, 3.0F, Fade(crest, .85F));
        DrawLineEx({previous.x, previous.y + 7}, {next.x, next.y + 7}, 1.5F, Fade(crest, .30F));
        previous = next;
    }
}

/// Drawn after the rock: haze over any rock above the waterline (lighter, farther) and a soft bright
/// gradient just below the wave line, so walls dissolve into the surface instead of being cut off.
void draw_surface_haze(Rectangle view, float time) {
    constexpr Color bright{190, 238, 230, 255};
    const float left = view.x - 40, right = view.x + view.width + 40;
    const float top = view.y - 40;
    constexpr float step = 14, depth = 26;
    const auto vertex = [](Vector2 v, Color c) { rlColor4ub(c.r, c.g, c.b, c.a); rlVertex2f(v.x, v.y); };
    rlBegin(RL_TRIANGLES);
    for (float x = left; x <= right; x += step) {
        const float ya = surface_wave(x, time), yb = surface_wave(x + step, time);
        sky_strip(x, step, ya, yb, top, .84F, .70F, .52F);
        const Color glow = Fade(bright, .36F), none = Fade(bright, 0);
        vertex({x, ya}, glow); vertex({x, ya + depth}, none); vertex({x + step, yb + depth}, none);
        vertex({x, ya}, glow); vertex({x + step, yb + depth}, none); vertex({x + step, yb}, glow);
    }
    rlEnd();
}

void draw_boundaries(const World& world, Rectangle view, const WaterLight& light, float time) {
    constexpr Color outside{4, 10, 23, 255};
    const float right = view.x + view.width, bottom = view.y + view.height;
    if (view.x < 0) DrawRectangleRec({view.x, view.y, -view.x, view.height}, outside);
    if (right > world.size.x) DrawRectangleRec({world.size.x, view.y, right - world.size.x, view.height}, outside);
    if (view.y < 0) draw_surface(view, time);
    if (bottom > world.size.y) DrawRectangleRec({view.x, world.size.y, view.width, bottom - world.size.y}, outside);
    // The basin draws its own rock walls and floor; the flat floor fringe is for rectangle worlds.
    if (draw_terrain(world, view, TerrainLight{light.center, light.darkness, light.range}, time)) {
        if (view.y < 0) draw_surface_haze(view, time);
        return;
    }
    if (bottom < world.size.y - 140) return;
    const int start = std::max(0, static_cast<int>(view.x / 77) - 1);
    for (int i = start; i * 77.0F < std::min(world.size.x, right + 77); ++i) {
        const Vec2 base{i * 77.0F + 20, world.size.y - 2};
        const float height = 30 + (i * 61 % 84);
        const float sway = std::sin(time * 1.3F + i * .7F) * 13;
        const auto color = Fade(Color{76, 117, 157, 255}, .57F * light.visibility({base.x, base.y - height / 2}));
        const Vector2 stem{base.x + sway * .45F, base.y - height * .58F};
        DrawLineEx(point(base), stem, 3, color);
        DrawLineEx(stem, {base.x + sway, base.y - height}, 2, color);
        DrawLineEx(stem, {base.x - 16 + sway * .66F, base.y - height * .82F}, 2, color);
    }
}

/// Food is warm gold at every depth (docs/ART_DIRECTION.md section 3) and value layer 3 (section 2): below
/// the sunlight it shrinks to a small point, because the same bright diamond on dark water outshines every
/// creature. The deep golds are saturated enough that the depth grade does not wash them toward teal.
struct FoodLook {
    Color color;
    float size;  ///< Fraction of the food radius drawn.
    float halo;  ///< Halo strength in the colour layer.
    float glow;  ///< Strength in the light layer (1 = sunlight).
    float floor; ///< Least opacity outside the school's vision light.
};

FoodLook food_look(Zone zone) {
    if (zone == Zone::midnight) return {{236, 184, 90, 255}, .90F, .26F, .60F, .66F};
    if (zone == Zone::twilight) return {{204, 156, 76, 255}, .78F, .20F, .45F, .38F};
    return {plankton, 1.0F, .38F, 1.0F, .38F};
}

void draw_food(const World& world, Rectangle view, const WaterLight& light) {
    for (const auto& food : world.food) {
        if (!food.active() || !CheckCollisionCircleRec(point(food.position), 9, view)) continue;
        const auto look = food_look(zone_at(world.depth_at(food.position)));
        const float intensity = std::max(look.floor, light.visibility(food.position));
        if (food.scraps) {
            for (unsigned i = 0; i < food.portions; ++i) {
                const float spread = 1 + .015F * (Food::scrap_duration - food.lifetime);
                const Vec2 offset{(static_cast<float>(i) - 1) * spread, (i % 2) * spread};
                const auto fragment = point(food.position + offset);
                DrawLineEx({fragment.x + 1, fragment.y - 6}, fragment, 1, Fade(plankton, .35F * intensity));
                DrawPoly(fragment, 3, 2.9F, 24 + i * 31, Fade(plankton, intensity));
            }
            continue;
        }
        DrawCircleGradient(static_cast<int>(food.position.x), static_cast<int>(food.position.y), 9,
                           Fade(look.color, look.halo * intensity), Fade(look.color, 0));
        DrawPoly(point(food.position), 4, Food::radius * look.size, 0, Fade(look.color, intensity));
    }
}

void draw_ink(const World& world, Rectangle view, float time) {
    for (const auto& ink : world.ink) {
        if (!CheckCollisionCircleRec(point(ink.center), InkCloud::radius, view)) continue;
        constexpr Color cloud{24, 17, 49, 255};
        constexpr Color fringe{72, 52, 111, 255};
        const float age = 1.0F - static_cast<float>(ink.ticks) / InkCloud::duration;
        const float opacity = 1 - smooth(.60F, 1, age);
        const float scale = (.64F + .46F * smooth(0, .28F, age)) * (1 - .32F * smooth(.62F, 1, age));
        DrawCircleGradient(ink.center.x, ink.center.y, InkCloud::radius * scale,
                           Fade(cloud, .95F * opacity), Fade(cloud, 0));
        for (int i = 0; i < 8; ++i) {
            const float angle = i * 2.4F + time * .23F;
            const auto p = ink.center + Vec2{std::cos(angle), std::sin(angle)} * ((26 + i * 7) * scale);
            DrawCircleGradient(p.x, p.y, (48 + i % 3 * 9) * scale,
                               Fade(fringe, .37F * opacity), Fade(fringe, 0));
        }
    }
}

/// Late-surplus shallow hunters spawn 1.35x larger; the published body size is the only tell.
bool mature_hunter(const Agent& fish) {
    return fish.species == Species::shallow_hunter &&
           fish.body_size >= species_parameters(Species::shallow_hunter).size * 1.2F;
}

/// Cheap deterministic hash in [0, 1) for presentation-only variation (no RNG state).
float hash01(unsigned a, unsigned b) {
    unsigned h = a * 0x9E3779B1U ^ (b + 0x7F4A7C15U) * 0x85EBCA6BU;
    h ^= h >> 15; h *= 0x2C1B3C6DU; h ^= h >> 12;
    return static_cast<float>(h & 0xFFFFU) / 65536.0F;
}

/// Soft drifting motes marking the inner nursery refuge (only the 240 radius protects, not the spawn-avoid one).
void draw_nursery_refuge(const Simulation& run, Rectangle view, float time) {
    const auto& anchor = run.world().nursery;
    if (!anchor) return;
    const auto tick = static_cast<float>(run.tick());
    constexpr float total = static_cast<float>(Simulation::nursery_refuge_ticks);
    constexpr float warning = 300.0F;   // the last 5 s
    constexpr float fade_out = 90.0F;   // brief trace after expiry
    const float left = total - tick;
    if (left <= -fade_out) return;
    const float radius = Simulation::nursery_refuge_radius;
    if (!CheckCollisionCircleRec(point(*anchor), radius + 20, view)) return;
    const float urgency = 1 - smooth(0, warning, std::max(0.0F, left));
    const float level = left > 0 ? 1.0F : .35F * (1 + left / fade_out);
    const float rate = 1.3F + 5.0F * urgency;
    const float breath = .78F + .22F * std::sin(time * rate);
    // Quiet while there is time (it must not dominate the opening); full strength from the last 5 s on,
    // ramping up over the three quarters of a second before them.
    const float alarm = 1 - smooth(warning, warning + 45, left);
    const float dot = .70F + .30F * alarm, strength = .50F + .50F * alarm;
    constexpr Color moss{118, 214, 196, 255};
    constexpr int motes = 56;
    for (int i = 0; i < motes; ++i) {
        const float seed = hash01(static_cast<unsigned>(i), 5);
        // Thinning: motes drop out one by one as the window closes, and survivors flicker.
        if (left > 0 && seed < urgency * .62F) continue;
        float flicker = 1;
        if (urgency > 0 && left > 0) flicker = .35F + .65F * std::abs(std::sin(time * (7 + 9 * seed) + i));
        const float angle = 2 * PI * i / motes + time * .05F * (seed - .5F) + .06F * std::sin(time * .6F + i * 1.7F);
        const float wobble = 4.0F * std::sin(time * .8F + i * 2.3F);
        const auto p = *anchor + Vec2{std::cos(angle), std::sin(angle)} * (radius + wobble);
        const float size = (2.2F + 1.8F * seed) * dot;
        const float alpha = .62F * level * breath * flicker * strength;
        DrawCircleGradient(static_cast<int>(p.x), static_cast<int>(p.y), size * 5, Fade(moss, alpha * .42F), Fade(moss, 0));
        DrawCircleV(point(p), size, Fade(moss, alpha));
    }
    // A few motes drift inside the boundary so the safe water reads as a place, not just an edge.
    for (int i = 0; i < 10; ++i) {
        const float seed = hash01(static_cast<unsigned>(i), 11);
        const float angle = 2 * PI * seed + time * .03F;
        const float reach = radius * (.25F + .6F * hash01(static_cast<unsigned>(i), 17));
        const auto p = *anchor + Vec2{std::cos(angle), std::sin(angle * 1.3F)} * reach;
        DrawCircleV(point(p), 1.8F * dot,
                    Fade(moss, .30F * strength * level * breath * (left > 0 ? 1 - .7F * urgency : 1.0F)));
    }
}

void draw_hunt_cue(const Simulation& run, const Agent& fish, float visibility, float& scale) {
    if (fish.pack_leader != 0 && fish.pack_leader != fish.id) {
        if (const auto* leader = run.find_agent(fish.pack_leader)) {
            const auto gap = leader->position - fish.position;
            for (int i = 1; i <= 9; ++i) {
                DrawCircleV(point(fish.position + gap * (i / 10.0F)), 1.8F,
                            Fade(Color{255, 154, 105, 255}, .52F * visibility));
            }
        }
    }
    const auto p = point(fish.position);
    const float size = fish.size();
    if (fish.attack.phase == AttackPhase::windup) {
        const auto tuning = predator_tuning(zone_at(run.world().depth_at(fish.position)));
        const bool boss = fish.species == Species::leviathan;
        const unsigned duration = boss ? Simulation::leviathan_windup : tuning.windup_ticks;
        const bool mature = mature_hunter(fish);
        // Mature hunters wind up faster, so their telegraph peaks earlier and starts brighter.
        const float charge = std::min(1.0F, (1.0F - std::min(1.0F, static_cast<float>(fish.attack.ticks) / duration)) *
                                            (mature ? 1.35F : 1.0F));
        scale *= 1 - .23F * charge;
        const Color flare = boss ? Color{255, 132, 81, 255} : danger_light;
        // Mature hunters wind up faster, so their glow starts higher and spreads wider.
        const float glow = boss ? .40F + .32F * charge : (mature ? .28F : .14F) + (mature ? .44F : .36F) * charge;
        DrawCircleGradient(p.x, p.y, (boss ? 3.1F : mature ? 2.1F : 1.75F) * size, Fade(flare, glow * visibility),
                           Fade(danger_light, 0));
    }
}

/// Attack heading cues (windup dashes, lunge streaks). Drawn after every creature, so a packed school
/// cannot hide where the strike is going; they stay thin enough not to cover the school itself.
void draw_attack_path(const Simulation& run, const Agent& fish, float visibility) {
    const float size = fish.size();
    if (fish.attack.phase == AttackPhase::windup) {
        const auto tuning = predator_tuning(zone_at(run.world().depth_at(fish.position)));
        const bool boss = fish.species == Species::leviathan;
        const unsigned duration = boss ? Simulation::leviathan_windup : tuning.windup_ticks;
        const float charge = std::min(1.0F, (1.0F - std::min(1.0F, static_cast<float>(fish.attack.ticks) / duration)) *
                                            (mature_hunter(fish) ? 1.35F : 1.0F));
        // The boss dashes are a saturated ember and ignore the vision falloff: half-transparent orange over dark
        // water turned tan, which reads as gold (gang up) instead of danger.
        const Color flare = boss ? Color{255, 78, 62, 255} : danger_light;
        const float seen = boss ? std::max(.90F, visibility) : visibility;
        const float reach = species_parameters(fish.species).speed * tuning.speed_multiplier *
                            (2.5F * Simulation::lunge_ticks / 60);
        for (int i = 0; i < 5; ++i) {
            const auto start = fish.position + fish.attack.heading * (size + i * reach / 5);
            const auto end = start + fish.attack.heading * (reach / 9);
            DrawLineEx(point(start), point(end), boss ? 3.5F + 2.5F * charge : 2 + 2 * charge,
                       Fade(flare, (boss ? .88F + .12F * charge : .38F + .57F * charge) * seen));
        }
    } else if (fish.attack.phase == AttackPhase::lunge) {
        const Vec2 side{-fish.attack.heading.y, fish.attack.heading.x};
        for (int i = -2; i <= 2; ++i) {
            // Starts behind the body so the streaks never cross the predator's own silhouette.
            const auto start = fish.position + side * (i * size * .22F) - fish.attack.heading * (size * 1.1F);
            const auto tail = fish.position + side * (i * size * .22F) -
                              fish.attack.heading * (size * (2.9F - .38F * std::abs(i)) + 20);
            DrawLineEx(point(start), point(tail), std::max(1.5F, size * .075F),
                       Fade(danger_light, visibility * (i == 0 ? .50F : .22F)));
        }
    }
}

void draw_escape(const Agent& fish, float time, float opacity) {
    const auto pace = std::min(1.0F, static_cast<float>(length_squared(fish.velocity)) / (160 * 160));
    const Vec2 side{-fish.facing.y, fish.facing.x};
    for (int i = -1; i <= 1; ++i) {
        const float d = 2.0F + .21F * std::sin(time * 12 + i * 2 + fish.id % 17);
        const auto start = fish.position - fish.facing * (fish.body_size * d) + side * (i * fish.body_size * .39F);
        DrawLineEx(point(start), point(start - fish.facing * (fish.body_size * (.52F + .52F * pace))),
                   i == 0 ? 1.8F : 1.15F, Fade(prey_light, opacity * (i == 0 ? .90F : .65F)));
    }
}

void draw_hitboxes(const Agent& fish) {
    const auto shape = fish_geometry(fish.pose());
    DrawCircleLinesV(point(shape.back), shape.body_radius, SKYBLUE);
    DrawCircleLinesV(point(shape.front), shape.body_radius, SKYBLUE);
    DrawCircleLinesV(point(shape.mouth), shape.mouth_radius, GOLD);
}

struct EdgeThreat {
    Vec2 position{};
    double distance = std::numeric_limits<double>::infinity();
};
using Threats = std::array<EdgeThreat, 4>;

void register_threat(Threats& threats, const Agent& fish, Rectangle view, Vec2 center) {
    const Vec2 from = fish.position - center;
    const double distance = length_squared(from);
    const float margin = 225 + fish.body_size;
    if (!CheckCollisionCircleRec(point(fish.position), margin, view)) return;
    const double closing = -static_cast<double>(from.x) * fish.velocity.x -
                           static_cast<double>(from.y) * fish.velocity.y;
    if (closing <= 0) return;
    const float x = fish.position.x - (view.x + view.width / 2);
    const float y = fish.position.y - (view.y + view.height / 2);
    const auto side = std::abs(x / view.width) > std::abs(y / view.height) ? (x < 0 ? 0 : 1) : (y < 0 ? 2 : 3);
    if (distance < threats[side].distance) threats[side] = {fish.position, distance};
}

/// Arrows toward nearby off-screen hunters, kept clear of the interface panels in `zones`.
void draw_threats(const Threats& threats, Camera2D camera, float time, Vector2 size, UiZones& zones) {
    const Vector2 origin{size.x * .5F, size.y * .5F};
    for (const auto& threat : threats) {
        if (!std::isfinite(threat.distance)) continue;
        const auto p = GetWorldToScreen2D(point(threat.position), camera);
        const float dx = p.x - origin.x, dy = p.y - origin.y;
        const float across = (origin.x - 18) / std::max(1.0F, std::abs(dx));
        const float down = (origin.y - (dy < 0 ? 45 : 23)) / std::max(1.0F, std::abs(dy));
        const float hit = std::min(across, down);
        Vector2 edge{origin.x + dx * hit, origin.y + dy * hit};
        constexpr float reach = 14;
        const auto clear = zones.clear({edge.x - reach, edge.y - reach, 2 * reach, 2 * reach}, size.y);
        edge.y = clear.y + reach;
        zones.add(clear);
        const float angle = std::atan2(dy, dx);
        const auto arrow = [&](float forward, float side) {
            return Vector2{edge.x + forward * std::cos(angle) - side * std::sin(angle),
                           edge.y + forward * std::sin(angle) + side * std::cos(angle)};
        };
        // Kept readable but quieter than the creatures (docs/ART_DIRECTION.md section 6).
        DrawCircleGradient(static_cast<int>(edge.x), static_cast<int>(edge.y), 28,
                           Fade(danger_light, .26F + .12F * std::sin(time * 8)), Fade(danger_light, 0));
        DrawTriangle(arrow(10, 0), arrow(-6, -8), arrow(-6, 8), Fade(danger_light, .85F));
        DrawTriangle(arrow(4, 0), arrow(-4, -4), arrow(-4, 4), Fade(Color{255, 217, 221, 255}, .8F));
    }
}

void draw_stung(const UiFont& font, const Agent& fish, float time) {
    constexpr Color spark{173, 227, 255, 255};
    const auto head = fish.position + fish.facing * (.52F * fish.size()) + Vec2{0, -.95F * fish.size()};
    for (int i = 0; i < 3; ++i) {
        const float flicker = .45F + .48F * std::abs(std::sin(time * 31 + i * 1.94F));
        const auto start = head + Vec2{(i - 1) * 7.0F, i % 2 * -6.0F};
        const auto corner = start + Vec2{-3, -5};
        DrawLineEx(point(start), point(corner), 1.4F, Fade(spark, flicker));
        DrawLineEx(point(corner), point(corner + Vec2{4, -4}), 1.4F, Fade(spark, flicker));
    }
    const auto age = Agent::paralysis_duration - std::min(Agent::paralysis_duration, fish.paralysis_ticks);
    if (age < 32) font.text("STUNG", head.x - 20, head.y - 16 - age * .55F, ui_type::small, Fade(spark, 1 - age / 32.0F));
}

/// Amount of deep-water silhouette styling at a depth fraction (midnight zone starts at 0.60).
float deep_style(float depth) { return smooth(.55F, .66F, depth); }

/// From the twilight zone down, relation cues move from rings to rim light (ART_DIRECTION section 6).
float rim_cue(float depth) { return smooth(.30F, .46F, depth); }

/// Rim colour that tells the relation at a glance: green swallow, gold gang up, ember flee.
Color relation_rim(FoodRelation relation) {
    return relation == FoodRelation::danger ? Color{255, 98, 74, 255}
         : relation == FoodRelation::swarm ? swarm_light : prey_light;
}

/// Where the lure glow sits: on the traced bulb (after stalk sway) when art is present, else the sim's lure point.
Vector2 lure_glow_position(const Agent& fish, float time) {
    if (const auto bulb = creature_art().lure(fish, time)) return *bulb;
    const auto lure = angler_lure(fish);
    return {lure.x, lure.y};
}

/// How much of a school member is covered by members drawn after it (they sit on top): 0 free, 1 buried.
/// `school` holds the members in draw order. Continuous in distance, so the depth shade never pops.
float school_cover(std::span<const Agent* const> school, const Agent& fish) {
    float cover = 0;
    bool above = false;
    const float reach = fish.size() * 2.2F;
    for (const auto* other : school) {
        if (other == &fish) { above = true; continue; }
        if (!above) continue;
        const auto gap = static_cast<float>(length_squared(other->position - fish.position));
        if (gap < reach * reach) cover += 1 - smooth(fish.size() * .7F, reach, std::sqrt(gap));
    }
    return std::min(1.0F, cover / 2.5F);
}

void draw_agents(const UiFont& font, const Simulation& run, const ViewState& state, Rectangle view,
                 const WaterLight& light, bool in_kelp, Threats& threats, bool& pursued) {
    // Reject the vast majority of the ocean before geometry and relationship work.
    const float margin = species_parameters(Species::leviathan).size * 3 + 4;
    const Rectangle nearby{view.x - margin, view.y - margin, view.width + 2 * margin, view.height + 2 * margin};
    std::vector<const Agent*> school;
    school.reserve(run.population());
    for (const auto& fish : run.world().agents) {
        if (fish.player()) school.push_back(&fish);
    }
    // Two passes: everything else first, then the school on top so it is never buried.
    for (int layer = 0; layer < 2; ++layer)
    for (const auto& fish : run.world().agents) {
        if (fish.player() != (layer == 1)) continue;
        if (!CheckCollisionPointRec(point(fish.position), nearby)) continue;
        const bool player = fish.player();
        const bool on_screen = CheckCollisionPointRec(point(fish.position), view);
        const bool visible = CheckCollisionCircleRec(point(fish.position), fish.size() * 2.9F + 3, view);
        const auto relation = player ? FoodRelation::swallow : food_relation(run.body_size(), fish.size());
        if (!on_screen && relation == FoodRelation::danger && !fish.camouflaged) register_threat(threats, fish, view, light.center);
        if (!visible) continue;
        Color tint = species_tints[static_cast<std::size_t>(fish.species)];
        const bool edible = !player && relation == FoodRelation::swallow;
        // In deep water the rim and eyes carry the relation, so bodies stay dark.
        const float body_cue = player ? 1.0F : 1 - deep_style(run.world().depth_at(fish.position));
        if (edible) tint = ColorLerp(tint, prey_light, .90F * body_cue);
        pursued = pursued || fish.motion == Motion::hunting_player;
        // From the twilight down the rim light and eyes say "danger", so a hunting body is only nudged toward red.
        const float hunt_cue = body_cue * (1 - .65F * rim_cue(run.world().depth_at(fish.position)));
        if (fish.motion == Motion::hunting_player) tint = ColorLerp(tint, danger_light, .78F * hunt_cue);
        const float visibility = player ? 1 : light.visibility(fish.position);
        if (fish.camouflaged) {
            draw_creature(fish, state.time, tint, .16F * visibility, 1);
            continue;
        }
        if (fish.species == Species::angler && fish.attack.phase == AttackPhase::idle && fish.sated_ticks == 0) {
            constexpr Color lure_color{227, 171, 245, 255};
            const auto lure = lure_glow_position(fish, state.time);
            DrawCircleGradient(lure.x, lure.y, 12, Fade(lure_color, .65F), Fade(lure_color, 0));
        }
        if (luminous(fish.species) && visibility < .99F) {
            draw_creature(fish, state.time, tint, (1 - visibility) * .68F, 1, true);
        }
        if (visibility < .04F) continue;
        // Deep water: dark silhouettes whose rim light carries the relation instead of rings.
        const float fish_depth = run.world().depth_at(fish.position);
        // The school stays the brightest thing, but dims a little in deep water so it does not glare.
        const bool mature = mature_hunter(fish);
        // Mature hunters read darker and more saturated, with an ember rim (see draw below).
        // The school is a touch darker everywhere so packed groups read as fish, not a mint blob.
        // Fish that threaten you start turning into mid-dark silhouettes already in the twilight.
        const bool looming = !player && relation == FoodRelation::danger && fish.species != Species::jellyfish;
        const float shade = player ? .14F + .30F * deep_style(fish_depth)
                                   : std::max({deep_style(fish_depth), mature ? .38F : 0.0F,
                                               looming ? .50F * rim_cue(fish_depth) : 0.0F});
        const float cue = player ? 0.0F : rim_cue(fish_depth);
        if (edible && fish.body_size >= 6) {
            // A small feathered mint halo reads as prey, without adding another threat ring.
            DrawCircleGradient(static_cast<int>(fish.position.x), static_cast<int>(fish.position.y),
                               fish.body_size * 1.66F, Fade(prey_light, .32F * visibility * (1 - .6F * shade)),
                               Fade(prey_light, 0));
        }
        if (fish.motion == Motion::fleeing) draw_escape(fish, state.time, visibility);
        // Shallow water keeps rings, thinner and fainter so they sit under the art (owner choice B).
        if (cue < 1) draw_relation(fish, relation, state.time, visibility * (1 - cue), .30F);
        float scale = 1;
        if (fish.inflated()) {
            const auto left = fish.trait_ticks - Agent::inflation_cooldown;
            const float age = static_cast<float>(Agent::inflation_duration - left);
            scale += .8F * smooth(0, 12, age) * smooth(0, 18, static_cast<float>(left)) +
                     .16F * std::sin(age * .45F) * (1 - smooth(0, 30, age));
        }
        if (fish.species == Species::octopus && fish.trait_ticks > Agent::camouflage_cooldown - 30) {
            const float reveal = (fish.trait_ticks - (Agent::camouflage_cooldown - 30)) / 30.0F;
            DrawCircleGradient(fish.position.x, fish.position.y, fish.size() * 2.0F,
                               Fade(interface_violet, reveal * .50F), Fade(interface_violet, 0));
        }
        draw_hunt_cue(run, fish, std::max(.48F, visibility), scale);
        if (player) {
            const float pulse = state.banner.pulse();
            scale += .38F * pulse;
            if (run.frenzied()) {
                tint = ColorLerp(tint, frenzy_light, .7F);
                // Echoes read as motion blur only at sprint pace: cruise-speed copies stacked up
                // like separate fish (owner note 2026-12-09), so they fade in above cruise speed.
                const float rush =
                    std::sqrt(fish.velocity.x * fish.velocity.x + fish.velocity.y * fish.velocity.y);
                if (const float gate = smooth(250.0F, 340.0F, rush); gate > 0) {
                    for (int trail = 3; trail > 0; --trail) {
                        Agent echo = fish;
                        echo.position = fish.position - fish.velocity * (.038F * trail);
                        draw_creature(echo, state.time - trail * .035F, frenzy_light,
                                      (.34F / trail) * gate, scale, false, 0, Paint::flat);
                    }
                }
                DrawCircleGradient(fish.position.x, fish.position.y, fish.body_size * 2.4F,
                                   Fade(frenzy_light, .54F), Fade(frenzy_light, 0));
            } else if (run.sprinting() || pulse > 0) {
                DrawCircleGradient(static_cast<int>(fish.position.x), static_cast<int>(fish.position.y),
                                   fish.body_size * (1.85F + pulse),
                                   Fade(tint, .20F + .48F * pulse), Fade(tint, 0));
            }
        }
        const float opacity = player && in_kelp ? .65F : visibility;
        if (player && in_kelp) tint = ColorLerp(tint, Color{111, 213, 157, 255}, .45F);
        if (fish.paralysis_ticks != 0) {
            Agent twitch = fish;
            twitch.position.y += 2.0F * std::sin(state.time * 43 + fish.id);
            twitch.facing = normalized(fish.facing + Vec2{-fish.facing.y, fish.facing.x} *
                                        (.16F * std::sin(state.time * 39 + fish.id)));
            draw_creature(twitch, 0, Color{155, 166, 172, 255}, opacity, scale, false, shade * .6F, Paint::natural, .75F);
            draw_stung(font, twitch, state.time);
        } else {
            if (cue > 0) {
                // Light from above: the rim copy sits slightly higher and larger behind the body.
                const bool hunting = fish.motion == Motion::hunting_player || fish.attack.phase != AttackPhase::idle;
                Agent rim = fish;
                rim.position.y -= fish.size() * .045F;
                const float weight = relation == FoodRelation::swarm ? .55F : hunting ? 1.0F : .78F;
                // Large deep-water fish you cannot swallow get a thin top-lit edge in a darkened relation colour
                // (ember = flee, gold = gang up): a same-size copy shifted up shows only the upper rim, so the
                // silhouette reads against dark rock without changing what the colour means.
                const bool big_deep = relation != FoodRelation::swallow && fish.size() >= 34 &&
                                      deep_style(fish_depth) > .5F;
                // The Leviathan's side rim stays a deep teal silhouette light; the relation edge below carries the top.
                const Color rim_color = fish.species == Species::leviathan ? Color{47, 111, 115, 255}
                                                                           : relation_rim(relation);
                draw_creature(rim, state.time, rim_color, opacity * cue * weight, scale * 1.05F, false, 0,
                              Paint::flat);
                if (big_deep) {
                    constexpr Color ember_edge{190, 66, 48, 255}, gold_edge{184, 146, 66, 255};
                    Agent top = fish;
                    top.position.y -= std::clamp(fish.size() * .02F, 2.0F, 3.5F);
                    draw_creature(top, state.time, relation == FoodRelation::danger ? ember_edge : gold_edge,
                                  opacity * cue, scale, false, 0, Paint::flat);
                }
            }
            if (mature) {
                Agent ember = fish;
                ember.position.y -= fish.size() * .05F;
                draw_creature(ember, state.time, Color{255, 112, 66, 255}, opacity * .85F, scale * 1.10F, false, 0,
                              Paint::flat);
            }
            if (player) {
                // A dark rim keeps packed school members readable as individuals.
                draw_creature(fish, state.time, Color{6, 14, 22, 255}, opacity * .5F, scale * 1.05F, false, 0,
                              Paint::flat);
            }
            // Traced art keeps its own colours; cue tints only nudge them.
            const float recolor = player ? (run.frenzied() ? .45F : in_kelp ? .30F : 0.0F)
                                : edible ? .50F * body_cue
                                : fish.motion == Motion::hunting_player ? .55F * hunt_cue : 0.0F;
            // Dense schools: members covered by others sit lower in value (they are "behind"), mixed toward a deep
            // green rather than grey so the hue survives the depth grade, plus a small brightness step by id.
            float body_shade = shade;
            float body_recolor = recolor;
            if (player) {
                const float dense = smooth(6, 16, static_cast<float>(run.population()));
                body_shade = std::clamp(shade + (static_cast<float>(fish.id % 3) - 1) * .04F * (.5F + .5F * dense),
                                        0.0F, 1.0F);
                // Frenzy and kelp already recolour the school; their tint wins. Without traced art the tint is the
                // body colour itself, so it is left alone there.
                if (recolor <= 0 && creature_art().has(Species::player)) {
                    constexpr Color behind{6, 104, 66, 255};
                    tint = behind;
                    body_recolor = .36F * school_cover(school, fish);
                }
            }
            draw_creature(fish, state.time, tint, opacity, scale, false, body_shade, Paint::natural, body_recolor);
            // White-hot bite flash (~0.08 s): a flat additive-looking copy so traced art cannot hide it.
            for (const auto& flash : state.flashes) {
                if (flash.id != fish.id) continue;
                draw_creature(fish, state.time, Color{255, 246, 220, 255}, std::min(1.0F, opacity * flash.strength * .9F),
                              scale * 1.03F, false, 0, Paint::flat);
                break;
            }
        }
        if (state.hitboxes) draw_hitboxes(fish);
    }
    for (const auto& fish : run.world().agents) {
        if (fish.player() || fish.camouflaged || fish.attack.phase == AttackPhase::idle) continue;
        if (!CheckCollisionPointRec(point(fish.position), nearby)) continue;
        const float visibility = light.visibility(fish.position);
        // Same gate as the body pass: no cue for a predator that is not drawn at all.
        if (visibility < .04F || !CheckCollisionCircleRec(point(fish.position), fish.size() * 2.9F + 3, view)) continue;
        draw_attack_path(run, fish, std::max(.48F, visibility));
    }
}

struct HudPulse { float meal = 0; float lost = 0; float birth = 0; };

/// Draw world-space event cues. The emissive variant (light layer) skips text.
HudPulse draw_feedback(const UiFont& font, std::span<const Feedback> cues, std::uint64_t tick, Rectangle view,
                       bool emissive = false) {
    HudPulse pulse;
    for (const auto& cue : cues) {
        if (cue.cue == Cue::none) continue;
        const float age = static_cast<float>(tick - cue.tick) / CombatFeedback::lifetime;
        if (age >= 1) continue;
        const float strength = (1 - age) * (1 - age);
        if (cue.cue == Cue::meal || cue.cue == Cue::impact) pulse.meal = std::max(pulse.meal, strength);
        if (cue.cue == Cue::lost) pulse.lost = std::max(pulse.lost, strength);
        if (cue.cue == Cue::birth) pulse.birth = std::max(pulse.birth, 1 - age);
        if (!CheckCollisionCircleRec(point(cue.position), 100, view)) continue;
        if (cue.cue == Cue::lost) {
            DrawCircleGradient(static_cast<int>(cue.position.x), static_cast<int>(cue.position.y), 42 + 18 * age,
                               Fade(danger_light, .8F * strength), Fade(danger_light, 0));
        } else if (cue.cue == Cue::birth) {
            DrawCircleGradient(static_cast<int>(cue.position.x), static_cast<int>(cue.position.y), 34,
                               Fade(school_light, .6F * strength), Fade(school_light, 0));
            if (emissive) continue;
            font.text("+1", cue.position.x - 9, cue.position.y - 30 - 26 * age, ui_type::large,
                      Fade(school_light, 1 - age));
        } else if (cue.cue == Cue::streak) {
            if (emissive) continue;
            font.text(TextFormat("%u kills", cue.count), cue.position.x - 23, cue.position.y - 39 - 32 * age,
                      ui_type::large, Fade(plankton, 1 - age));
        } else if (cue.cue == Cue::charge) {
            if (emissive) continue;
            const auto tint = Fade(Color{122, 221, 255, 255}, 1 - age);
            const auto p = point(cue.position);
            font.text(TextFormat("%ux", cue.count), p.x + 13 + 9 * age, p.y - 27 - 15 * age, ui_type::large, tint);
        } else if (cue.cue == Cue::impact) {
            for (int i = 0; i < 17; ++i) {
                const float angle = i * 2.4F + (cue.tick % 7);
                const float spread = 7 + std::sqrt(age) * (37 + (i * 17 % 39));
                const Vector2 spark{cue.position.x + spread * std::cos(angle),
                                    cue.position.y + spread * std::sin(angle)};
                DrawPoly(spark, 4, (i % 3 == 0 ? 4.8F : 2.2F) * (1 - age * .55F), i * 31,
                         Fade(i % 3 == 0 ? plankton : school_light, 1 - age));
            }
        } else {
            const Color color = cue.cue == Cue::meal ? school_light : plankton;
            for (int i = 0; i < (cue.cue == Cue::meal ? 6 : 3); ++i) {
                const float angle = i * 2.40F + (cue.tick % 15);
                const float radius = 4 + age * (19 + i * 4);
                const Vector2 spark{cue.position.x + radius * std::cos(angle), cue.position.y + radius * std::sin(angle)};
                DrawCircleSector(spark, 2.6F - age, 0, 360, 8, Fade(color, strength));
            }
        }
    }
    return pulse;
}

constexpr float hud_text_size = ui_type::body;
constexpr float hud_spacing = .5F;

void draw_hud_text(const UiFont& font, const char* label, float x, float y, Color color, float size = hud_text_size) {
    font.text(label, x, y, size, color, hud_spacing);
}

/// One element of the always-on status strip: icon, optional text and optional inline meter.
struct HudSegment {
    Icon icon;
    Color tint;
    char text[24]{};
    float meter = -1;       ///< Inline meter fill in [0, 1]; negative means no meter.
    Color meter_tint{};
    float underline = -1;   ///< Thin bar along the segment bottom (breeding progress); negative hides it.
    Color underline_tint{};
};

/**
 * Top HUD. Always on, left to right: school size (fish icon, "n / max", thin bar for the next birth),
 * level with growth, stamina, depth zone. Context meters (Frenzy / combo) sit below the centre;
 * state chips (spread, kelp cover) sit under the pause button. Colours come from ui_palette.
 */
void draw_hud(const UiFont& font, const Simulation& run, const ViewState& state, HudPulse pulse,
              bool in_kelp, float depth, float width, UiZones& zones) {
    // The whole top row (pause button and status strip) is off limits to world markers.
    zones.add({0, 0, width, ui_metrics::top_row_y + ui_metrics::top_row_height});
    constexpr float bar_y = ui_metrics::top_row_y, bar_h = ui_metrics::top_row_height;
    constexpr float pad = ui_metrics::panel_padding, gap = 26, icon_r = 8.5F, icon_gap = 7, meter_w = 52;
    const auto growth = run.growth_needed();
    const auto zone = zone_at(depth);
    const Icon zone_icon = zone == Zone::sunlight ? Icon::sun : zone == Zone::twilight ? Icon::twilight : Icon::moon;
    const Color zone_tint = zone == Zone::sunlight ? ui_palette::gold : zone == Zone::twilight
        ? Color{128, 164, 214, 255} : violet;
    const char* zone_label = zone == Zone::sunlight ? "Sunlight" : zone == Zone::twilight ? "Twilight" : "Midnight";
    const bool full = run.population() >= run.school_capacity();

    std::array<HudSegment, 4> segments{};
    segments[0] = {Icon::fish, ColorLerp(ui_palette::mint, ui_palette::ember, pulse.lost), {}, -1, {},
                   full ? -1.0F : run.breeding() / Simulation::breeding_goal,
                   ColorLerp(ui_palette::mint, ui_palette::text, pulse.meal)};
    std::snprintf(segments[0].text, sizeof segments[0].text, "%zu / %zu", run.population(), run.school_capacity());
    segments[1] = {Icon::level, violet, {}, growth > 0 ? std::min(1.0F, run.growth() / growth) : 1.0F, violet};
    std::snprintf(segments[1].text, sizeof segments[1].text, "Lv %u", run.level());
    segments[2] = {Icon::bolt, run.sprinting() ? ui_palette::mint : ui_palette::cool, {}, state.stamina_fill,
                   ColorLerp(run.sprinting() ? ui_palette::mint : ui_palette::cool, ui_palette::text, pulse.meal * .72F)};
    segments[3] = {zone_icon, zone_tint, {}, depth, zone_tint};
    std::snprintf(segments[3].text, sizeof segments[3].text, "%s", zone_label);

    // Every segment reserves room for its widest text, so the strip never changes width.
    const auto text_width = [&](const char* label) { return font.width(label, hud_text_size, hud_spacing); };
    static_assert(Simulation::player_limit < 100 && Simulation::max_level < 10, "HUD reserves these digit counts");
    std::array<float, 4> reserve{};
    for (int digit = 0; digit < 10; ++digit) {
        reserve[0] = std::max(reserve[0], text_width(TextFormat("%d%d / %d%d", digit, digit, digit, digit)));
        reserve[1] = std::max(reserve[1], text_width(TextFormat("Lv %d", digit)));
    }
    for (const char* name : {"Sunlight", "Twilight", "Midnight"}) reserve[3] = std::max(reserve[3], text_width(name));
    const float birth_slot = 3 + font.width("+1", ui_type::small, hud_spacing);  // after the school count
    const auto segment_width = [&](std::size_t i) {
        float w = 2 * icon_r;
        if (reserve[i] > 0) w += icon_gap + reserve[i];
        if (i == 0) w += birth_slot;
        if (segments[i].meter >= 0) w += icon_gap + meter_w;
        return w;
    };
    float content = 2 * pad + gap * static_cast<float>(segments.size() - 1);
    for (std::size_t i = 0; i < segments.size(); ++i) content += segment_width(i);
    // The centred strip leaves the pause button (left) and the debug panel (right) free.
    const float fit = std::min(1.0F, (width - 2 * 64.0F) / content);
    const float left = (width - content * fit) * .5F;

    rlPushMatrix();
    rlTranslatef(left, bar_y, 0);
    rlScalef(fit, fit, 1);
    draw_panel({0, 0, content, bar_h});
    float x = pad;
    for (std::size_t i = 0; i < segments.size(); ++i) {
        const auto& s = segments[i];
        const float start = x;
        draw_icon(s.icon, {x + icon_r, 14}, icon_r, s.tint);
        x += 2 * icon_r;
        if (s.text[0]) {
            x += icon_gap;
            font.text(s.text, x, 5, hud_text_size, s.icon == Icon::fish ? s.tint : ui_palette::text, hud_spacing);
            if (i == 0 && pulse.birth > 0) {
                draw_hud_text(font, "+1", x + text_width(s.text) + 3, 6, Fade(ui_palette::mint, pulse.birth), ui_type::small);
            }
            x += reserve[i] + (i == 0 ? birth_slot : 0.0F);
        }
        if (s.meter >= 0) {
            x += icon_gap;
            DrawRectangleRounded({x, 11, meter_w, 6}, 1, 5, Fade(ui_palette::muted, .30F));
            draw_meter({x, 11, meter_w, 6}, s.meter, s.meter_tint);
            x += meter_w;
        }
        if (s.underline >= 0) draw_meter({start, 25, x - start, 3}, s.underline, s.underline_tint);
        x += gap;
    }
    rlPopMatrix();

    // Context meter below the strip: Frenzy remaining time, or the combo chain that leads to Frenzy.
    const bool frenzied = run.frenzied();
    if (frenzied || run.feeding_combo() > 1) {
        char label[24];
        float fill;
        Color tint = ui_palette::gold;
        if (frenzied) {
            std::snprintf(label, sizeof label, "FRENZY");
            fill = std::min(1.0F, static_cast<float>(run.frenzy()) /
                                      static_cast<float>(Simulation::frenzy_max + run.effects().frenzy_bonus));
            tint = frenzy_light;
        } else {
            std::snprintf(label, sizeof label, "COMBO x%.1f", run.growth_multiplier());
            fill = std::min(1.0F, static_cast<float>(run.feeding_combo()) / Simulation::frenzy_threshold);
        }
        constexpr float meter = 120, h = 26;
        float label_width = font.width("FRENZY", ui_type::body, hud_spacing);
        for (int digit = 0; digit < 10; ++digit) {
            label_width = std::max(label_width, font.width(TextFormat("COMBO x%d.%d", digit, digit), ui_type::body, hud_spacing));
        }
        const float w = pad + 2 * icon_r + icon_gap + label_width + icon_gap + meter + pad;
        const float x0 = (width - w) * .5F, y0 = ui_metrics::below_top_row;
        const float glow = frenzied ? .55F + .25F * std::sin(state.time * 8) : .0F;
        zones.add({x0, y0, w, h});
        draw_panel({x0, y0, w, h}, interface_panel, frenzied ? Fade(tint, glow + .2F) : ui_palette::edge);
        draw_icon(Icon::flame, {x0 + pad + icon_r, y0 + h * .5F}, icon_r, tint);
        const float tx = x0 + pad + 2 * icon_r + icon_gap;
        font.text(label, tx, y0 + 5, ui_type::body, tint, hud_spacing);
        const Rectangle track{tx + label_width + icon_gap, y0 + 10, meter, 6};
        DrawRectangleRounded(track, 1, 5, Fade(ui_palette::muted, .30F));
        draw_meter(track, fill, tint);
    }

    // State chips under the pause button, only while the state applies.
    float chip_y = ui_metrics::below_top_row;
    const float chip_width = 10 + 2 * 7 + 6 + 10 +
        std::max(font.width("Spread", ui_type::small, hud_spacing), font.width("In kelp", ui_type::small, hud_spacing));
    const auto chip = [&](Icon icon, const char* label, Color tint) {
        constexpr float x = ui_metrics::margin, h = 24;
        zones.add({x, chip_y, chip_width, h});
        draw_panel({x, chip_y, chip_width, h}, interface_panel, ui_palette::edge, ui_metrics::radius_control);
        draw_icon(icon, {x + 10 + 7, chip_y + 12}, 7, tint);
        font.text(label, x + 10 + 14 + 6, chip_y + 5, ui_type::small, tint, hud_spacing);
        chip_y += h + ui_metrics::stack_gap;
    };
    if (run.spread() > 0) chip(Icon::spread, "Spread", ui_palette::cool);
    if (in_kelp) chip(Icon::kelp, "In kelp", ui_palette::mint);
}

/// Frame and header of the small centred cards, with the same metrics as the pause card:
/// card_padding inside radius_card corners, a spaced eyebrow label, a 38 px title and a muted line.
void draw_dialog(const UiFont& font, Rectangle card, const char* label, const char* title, const char* detail) {
    draw_panel(card, interface_panel, ui_palette::edge, ui_metrics::radius_card);
    const float x = card.x + ui_metrics::card_padding, y = card.y + ui_metrics::card_padding;
    font.text(label, x, y, ui_type::caption, ui_palette::mint, 1.55F);
    font.text(title, x - 2, y + 16, ui_type::title);
    font.text(detail, x, y + 64, ui_type::body, interface_muted);
}

void draw_screen_rim(Vector2 size, Color tint) {
    const Color clear = Fade(tint, 0);
    constexpr int rim = 101;
    DrawRectangleGradientEx({0, 0, size.x, rim}, tint, clear, clear, tint);
    DrawRectangleGradientEx({0, size.y - rim, size.x, rim}, clear, tint, tint, clear);
    DrawRectangleGradientEx({0, 0, rim, size.y}, tint, tint, clear, clear);
    DrawRectangleGradientEx({size.x - rim, 0, rim, size.y}, clear, clear, tint, tint);
}

/// What one frame of the world view knows; shared by the color, light and interface passes.
struct WorldPass {
    Camera2D camera{};
    Vec2 center{};
    float depth = 0;
    bool in_kelp = false;
    WaterLight light{};
    Rectangle view{};
    Threats threats{};
    bool pursued = false;
    HudPulse pulse{};
    float pixels_per_unit = 0;  ///< Physical framebuffer pixels per world unit (art level of detail).
};

/// Tells the creature art how large the world is on screen while world drawing runs.
class ArtScale {
public:
    explicit ArtScale(const WorldPass& pass) { CreatureArt::set_pixels_per_unit(pass.pixels_per_unit); }
    ~ArtScale() { CreatureArt::set_pixels_per_unit(0); }
    ArtScale(const ArtScale&) = delete;
    ArtScale& operator=(const ArtScale&) = delete;
};

WorldPass world_pass(const Simulation& run, Camera2D camera, Vector2 size) {
    WorldPass pass;
    pass.camera = camera;
    pass.center = run.game_over() ? Vec2{camera.target.x, camera.target.y} : run.school_center();
    pass.depth = run.world().depth_at(pass.center);
    pass.in_kelp = run.kelp_at(pass.center);
    pass.light = {pass.center, smooth(.58F, .60F, pass.depth), 258.0F * run.effects().perception};
    pass.view = camera_view(camera, size);
    return pass;
}

/// Ordinary colors of the ocean and everything in it (graded later when layered).
void draw_world(const UiFont& font, const Simulation& run, const ViewState& state, Vector2 size, WorldPass& pass,
                const HitParticles& hits) {
    const ArtScale art_scale(pass);
    const auto& world = run.world();
    draw_water(world, pass.view, pass.camera, pass.light, state.time, size);
    BeginMode2D(pass.camera);
    draw_water_marks(pass.view, pass.light, state.time);
    draw_boundaries(world, pass.view, pass.light, state.time);
    draw_landmarks(world, pass.view, state.time);
    draw_ink(world, pass.view, state.time);
    draw_food(world, pass.view, pass.light);
    draw_agents(font, run, state, pass.view, pass.light, pass.in_kelp, pass.threats, pass.pursued);
    hits.draw(state.time);
    pass.pulse = draw_feedback(font, state.feedback, run.tick(), pass.view);
    EndMode2D();
    rlLoadIdentity(); // The frame projection already accounts for framebuffer scaling.
}

/// The light layer: only things that emit light (docs/ART_DIRECTION.md section 4).
void draw_world_glow(const UiFont& font, const Simulation& run, const ViewState& state, const WorldPass& pass) {
    const ArtScale art_scale(pass);
    const auto& world = run.world();
    BeginMode2D(pass.camera);
    draw_landmark_glow(world, pass.view, state.time);
    for (const auto& food : world.food) {
        if (!food.active() || !CheckCollisionCircleRec(point(food.position), 12, pass.view)) continue;
        const auto look = food_look(zone_at(world.depth_at(food.position)));
        // Scraps are a short-lived reward cue and keep their full light.
        const float intensity = std::max(look.floor, pass.light.visibility(food.position)) *
                                (food.scraps ? .55F : look.glow);
        DrawCircleGradient(food.position.x, food.position.y, 10, Fade(look.color, .21F * intensity), Fade(look.color, 0));
        DrawPoly(point(food.position), 4, Food::radius * .7F * look.size, 0, Fade(look.color, .32F * intensity));
    }
    const float body_scale = 1 + .38F * state.banner.pulse();
    // The school's light uses max blending: a packed school reads as one glow instead
    // of adding up to a white blob. Max ignores alpha, so colors are pre-scaled.
    const auto scaled = [](Color color, float amount) {
        return Color{static_cast<unsigned char>(color.r * amount), static_cast<unsigned char>(color.g * amount),
                     static_cast<unsigned char>(color.b * amount), 255};
    };
    rlDrawRenderBatchActive();
    rlSetBlendFactors(RL_ONE, RL_ONE, RL_MAX);
    BeginBlendMode(BLEND_CUSTOM);
    // Match the traced school colour (mint) when artwork is present.
    const Color core = run.frenzied() ? frenzy_light
                     : creature_art().has(Species::player) ? Color{120, 240, 186, 255} : school_light;
    const float strength = pass.in_kelp ? .55F : 1.0F;
    for (const auto& fish : world.agents) {
        if (!fish.player() || !CheckCollisionCircleRec(point(fish.position), fish.size() * 3 + 8, pass.view)) continue;
        DrawCircleGradient(fish.position.x, fish.position.y, fish.body_size * 2.0F, scaled(core, .04F * strength),
                           Color{0, 0, 0, 255});
    }
    for (const auto& fish : world.agents) {
        if (!fish.player() || !CheckCollisionCircleRec(point(fish.position), fish.size() * 3 + 8, pass.view)) continue;
        draw_creature(fish, state.time, scaled(core, .07F * strength), 1, body_scale, false, 0, Paint::flat);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (const auto& fish : world.agents) {
        if (fish.player() || !CheckCollisionCircleRec(point(fish.position), fish.size() * 3 + 8, pass.view)) continue;
        if (fish.camouflaged) continue;
        const float visibility = pass.light.visibility(fish.position);
        const auto relation = food_relation(run.body_size(), fish.size());
        const Color tint = species_tints[static_cast<std::size_t>(fish.species)];
        const float shade = deep_style(world.depth_at(fish.position));
        const float cue = rim_cue(world.depth_at(fish.position));
        if (cue > 0 && visibility > .04F) {
            // Soft halo of the rim colour so silhouettes separate from the dark water.
            const bool hunting = fish.motion == Motion::hunting_player || fish.attack.phase != AttackPhase::idle;
            draw_creature(fish, state.time, relation_rim(relation),
                          cue * visibility * (relation == FoodRelation::danger ? (hunting ? .07F : .045F) : .02F), 1.14F,
                          false, 0, Paint::flat);
        }
        if (luminous(fish.species) || creature_art().has(fish.species)) {
            draw_creature(fish, state.time, ColorLerp(tint, WHITE, .25F), std::max(.35F, visibility), 1, true);
        }
        if (fish.species == Species::angler && fish.attack.phase == AttackPhase::idle && fish.sated_ticks == 0) {
            constexpr Color lure_color{227, 171, 245, 255};
            const auto lure = lure_glow_position(fish, state.time);
            DrawCircleGradient(lure.x, lure.y, 18, Fade(lure_color, .85F), Fade(lure_color, 0));
        }
        // Eyes carry the danger light; eyeless jellyfish keep their own spots only.
        // Deep predators glow faintly even while lurking, brighter once they hunt you.
        const bool engaged = fish.motion == Motion::hunting_player || fish.attack.phase != AttackPhase::idle;
        const bool threat = relation == FoodRelation::danger && fish.species != Species::jellyfish &&
            (engaged || shade > .5F || mature_hunter(fish));
        if (threat) {
            const auto eye = creature_eye(fish);
            const bool mature = mature_hunter(fish);
            const float charge = fish.attack.phase == AttackPhase::windup ? 1.0F : engaged ? .65F : mature ? .60F : .35F;
            const float seen = std::max(.5F, visibility);
            // Large deep predators get one step more: a wider glow and hotter core readable across the screen.
            const bool big = fish.size() >= 34 && shade > .5F;
            DrawCircleGradient(eye.x, eye.y,
                               std::max(6.0F, fish.size() * ((mature ? .42F : .36F) + .14F * charge)) * (big ? 1.15F : 1.0F),
                               Fade(danger_light, std::min(1.0F, charge * seen * (big ? 1.15F : 1.0F))), Fade(danger_light, 0));
            // A small hot core keeps the eye readable on distant or dark silhouettes.
            DrawCircleGradient(eye.x, eye.y, std::max(2.5F, fish.size() * .09F) * (big ? 1.3F : 1.0F),
                               Fade(Color{255, 196, 160, 255}, std::min(1.0F, .70F * charge * seen * (big ? 1.25F : 1.0F))),
                               Fade(danger_light, 0));
        }
        if (relation == FoodRelation::swallow && fish.body_size >= 6) {
            DrawCircleGradient(fish.position.x, fish.position.y, fish.body_size * 1.5F,
                               Fade(prey_light, .16F * visibility), Fade(prey_light, 0));
        }
    }
    BeginBlendMode(BLEND_ADDITIVE);
    draw_nursery_refuge(run, pass.view, state.time);
    draw_feedback(font, state.feedback, run.tick(), pass.view, true);
    EndMode2D();
    rlLoadIdentity();
}

/// Onboarding panel near the bottom centre: icon, headline and a muted detail line. Never covers the school.
Rectangle draw_guide_hint(const UiFont& font, const GuideHint& hint, Vector2 size, float bottom) {
    if (hint.alpha <= .01F) return {};
    constexpr float icon_r = 10, pad = ui_metrics::panel_padding, height = 50;
    const float width = std::max(font.width(hint.title, ui_type::body, .5F), font.width(hint.detail, ui_type::small, .5F)) + 2 * pad +
                        2 * icon_r + 10;
    const float x = (size.x - width) * .5F;
    const float y = bottom - height + (1 - hint.alpha) * 8;
    Icon icon = Icon::fish;
    Color accent = ui_palette::mint;
    switch (hint.topic) {
    case GuideTopic::move: icon = Icon::speed; accent = ui_palette::cool; break;
    case GuideTopic::eat: break;
    case GuideTopic::danger: icon = Icon::bolt; accent = ui_palette::ember; break;
    case GuideTopic::grow: icon = Icon::level; accent = ui_palette::accent; break;
    case GuideTopic::deeper: icon = Icon::twilight; accent = ui_palette::cool; break;
    case GuideTopic::twilight: icon = Icon::twilight; accent = Color{128, 164, 214, 255}; break;
    case GuideTopic::midnight: icon = Icon::moon; accent = ui_palette::accent; break;
    case GuideTopic::goal: icon = Icon::bite; accent = ui_palette::ember; break;
    }
    draw_panel({x, y, width, height}, Fade(interface_panel, hint.alpha), Fade(accent, .55F * hint.alpha));
    draw_icon(icon, {x + pad + icon_r, y + height * .5F}, icon_r, Fade(accent, hint.alpha));
    const float text_x = x + pad + 2 * icon_r + 10;
    font.text(hint.title, text_x, y + 7, ui_type::body, Fade(ui_palette::text, hint.alpha), .5F);
    font.text(hint.detail, text_x, y + 28, ui_type::small, Fade(ui_palette::muted, hint.alpha), .5F);
    return {x, y, width, height};
}

/// Edge arrow toward the off-screen Leviathan once the school is at (or one level below) the final level.
void draw_leviathan_marker(const UiFont& font, const Simulation& run, const ViewState& state, const WorldPass& pass,
                           Vector2 size, UiZones& zones) {
    if (!state.leviathan || run.level() + 1 < Simulation::max_level) return;
    const auto* boss = run.find_agent(*state.leviathan);
    if (!boss) return;
    const float reach = boss->size() * 1.2F;
    if (CheckCollisionCircleRec(point(boss->position), reach, pass.view)) return;
    const bool ready = run.level() >= Simulation::max_level;
    const Color tint = ready ? ui_palette::ember : ui_palette::gold;
    const float strength = (ready ? 1.0F : .62F) * (.82F + .18F * std::sin(state.time * 3.2F));
    const auto p = GetWorldToScreen2D(point(boss->position), pass.camera);
    const Vector2 center{size.x * .5F, size.y * .5F};
    const float dx = p.x - center.x, dy = p.y - center.y;
    const float across = (center.x - 30) / std::max(1.0F, std::abs(dx));
    const float down = (center.y - (dy < 0 ? 62 : 78)) / std::max(1.0F, std::abs(dy));
    const float hit = std::min(across, down);
    Vector2 pin{center.x + dx * hit, center.y + dy * hit};
    constexpr float half = 16;
    const auto arrow_box = zones.clear({pin.x - half, pin.y - half, 2 * half, 2 * half}, size.y);
    pin.y = arrow_box.y + half;
    zones.add(arrow_box);
    const float angle = std::atan2(dy, dx);
    const auto place = [&](float forward, float side) {
        return Vector2{pin.x + std::cos(angle) * forward - std::sin(angle) * side,
                       pin.y + std::sin(angle) * forward + std::cos(angle) * side};
    };
    DrawCircleGradient(static_cast<int>(pin.x), static_cast<int>(pin.y), 34, Fade(tint, .30F * strength), Fade(tint, 0));
    DrawTriangle(place(13, 0), place(-7, -10), place(-7, 10), Fade(tint, .92F * strength));
    DrawTriangle(place(6, 0), place(-4, -5), place(-4, 5), Fade(ui_palette::text, .78F * strength));
    const float metres = static_cast<float>(std::sqrt(length_squared(boss->position - pass.center))) / 10.0F;
    const bool deeper = boss->position.y > pass.center.y + 220;
    const char* label = TextFormat("LEVIATHAN  %.0f m%s", metres, deeper ? "  deeper" : "");
    const float w = font.width(label, ui_type::small, .75F);
    const auto text = zones.clear(
        {std::clamp(pin.x - w * .5F - std::cos(angle) * 46, ui_metrics::margin, size.x - ui_metrics::margin - w),
         std::clamp(pin.y - 7 - std::sin(angle) * 30, ui_metrics::margin, size.y - ui_metrics::margin - ui_type::small),
         w, ui_type::small}, size.y);
    zones.add(text);
    font.text(label, text.x, text.y, ui_type::small, Fade(tint, strength), .75F);
}

/// Placeholder health bars; the art branch owns the final look. Cue: how much is left of a fish the school
/// is biting, for the player only, shown about 2.5 s after each bite, low urgency (progress, not a warning).
/// The fill colour repeats the fish's ring: gold for gang-up prey, ember for a red-ring long shot.
void draw_wound_bars(const Simulation& run, const ViewState& state, const WorldPass& pass) {
    for (const auto& wound : state.wounds) {
        const auto* fish = run.find_agent(wound.id);
        if (!fish || !fish->wild_health || fish->species == Species::leviathan) continue;
        if (!CheckCollisionCircleRec(point(fish->position), fish->size() * 1.5F, pass.view)) continue;
        const float seen = pass.light.visibility(fish->position);
        if (seen < .04F) continue;
        const float fill = std::clamp(*fish->wild_health / wild_health_capacity(fish->species, fish->body_size),
                                      0.0F, 1.0F);
        const auto relation = food_relation(run.body_size(), fish->size());
        const Color tint = relation == FoodRelation::danger ? ui_palette::ember
                         : relation == FoodRelation::swarm ? ui_palette::gold : ui_palette::mint;
        const float alpha = wound.strength * std::max(.55F, seen);
        const auto head = GetWorldToScreen2D(point(fish->position - Vec2{0, fish->size() * .95F}), pass.camera);
        const float width = std::clamp(fish->size() * 1.5F * pass.camera.zoom, 26.0F, 84.0F);
        constexpr float height = 4;
        const Rectangle bar{head.x - width * .5F, head.y - 10 - height, width, height};
        DrawRectangleRec({bar.x - 1, bar.y - 1, bar.width + 2, bar.height + 2}, Fade(ui_palette::ink, .78F * alpha));
        DrawRectangleRec({bar.x, bar.y, bar.width * fill, bar.height}, Fade(tint, alpha));
    }
}

/// Placeholder boss bar under the status strip (and under the Frenzy/combo meter when that is up); the art
/// branch owns the final look. Cue: the Leviathan's remaining health, for the player, whenever it is on
/// screen; high salience during the final fight.
void draw_boss_bar(const UiFont& font, const Simulation& run, const ViewState& state, const WorldPass& pass,
                   Vector2 size, UiZones& zones) {
    if (!state.leviathan) return;
    const auto* boss = run.find_agent(*state.leviathan);
    if (!boss || !boss->wild_health) return;
    if (!CheckCollisionCircleRec(point(boss->position), boss->size() * 1.2F, pass.view)) return;
    const float fill = std::clamp(*boss->wild_health / wild_health_capacity(boss->species, boss->body_size),
                                  0.0F, 1.0F);
    constexpr float height = 8, label_gap = 4;
    const float width = std::min(320.0F, size.x * .3F);
    const char* label = "LEVIATHAN";
    const float x = (size.x - width) * .5F;
    // Stack below whatever already sits under the status strip instead of drawing over it.
    const auto slot = zones.clear({x - 2, ui_metrics::below_top_row, width + 4, ui_type::small + label_gap + height + 2},
                                  size.y);
    zones.add(slot);
    const float top = slot.y, bar_y = top + ui_type::small + label_gap;
    font.text(label, (size.x - font.width(label, ui_type::small, .75F)) * .5F, top, ui_type::small,
              ui_palette::ember, .75F);
    DrawRectangleRounded({x - 2, bar_y - 2, width + 4, height + 4}, 1, 6, Fade(ui_palette::ink, .82F));
    if (fill > 0) DrawRectangleRounded({x, bar_y, width * fill, height}, 1, 6, ui_palette::ember);
}

/// Whether a menu is a dimmed card over the world; the HUD is hidden behind it.
bool is_modal(Menu menu) noexcept {
    return menu == Menu::paused || menu == Menu::restart || menu == Menu::victory || menu == Menu::extinct ||
           menu == Menu::demo || menu == Menu::quit;
}

/// Screen-space interface over the world: alert rims and HUD; the HUD reserves its space in `zones`.
void draw_world_overlay(const UiFont& font, const Simulation& run, const ViewState& state, Vector2 size,
                        const WorldPass& pass, UiZones& zones) {
    if (run.frenzied() && !run.game_over()) {
        draw_screen_rim(size, Fade(frenzy_light, .29F + .055F * std::sin(state.time * 8)));
    }
    if (pass.pursued || state.loss_flash > 0) {
        const float pulse = pass.pursued ? .16F + .10F * std::sin(state.time * 7.0F) : 0.0F;
        draw_screen_rim(size, Fade(Color{132, 10, 37, 255}, pulse + .42F * state.loss_flash));
    }
    if (!run.game_over() && !is_modal(state.menu)) {
        draw_wound_bars(run, state, pass);
        draw_hud(font, run, state, pass.pulse, pass.in_kelp, pass.depth, size.x, zones);
        draw_boss_bar(font, run, state, pass, size, zones);
    }
}

/// Off-screen arrows and labels, placed after the panels so none of them ends up half hidden.
/// Order is priority: threats keep their spot first, then the Leviathan, then the landmark.
void draw_world_markers(const UiFont& font, const Simulation& run, const ViewState& state, Vector2 size,
                        const WorldPass& pass, UiZones& zones) {
    if (run.game_over() || is_modal(state.menu)) return;
    draw_threats(pass.threats, pass.camera, state.time, size, zones);
    draw_leviathan_marker(font, run, state, pass, size, zones);
    draw_landmark_marker(font, run.world(), pass.center, pass.camera, pass.view, size, zones);
}

/// Where the execution readout panel sits during play: right edge, under the top row.
Rectangle execution_bounds(Vector2 size) {
    constexpr float width = 286, height = 49;
    return {size.x - ui_metrics::margin - width, ui_metrics::below_top_row, width, height};
}

/// Backend, worker, population and timing readout: a panel under the top row on the right edge in
/// play, or one centred caption under the demo bar on front pages (`caption`).
void draw_execution_info(const UiFont& font, const Simulation& run, const ViewState& state, Vector2 size,
                         bool caption = false) {
    const auto& config = run.execution();
    const auto backend = backend_names[static_cast<std::size_t>(config.backend)];
    // Owned copies: TextFormat reuses a small ring of buffers.
    const std::string load = TextFormat("%s / %zu workers / %zu fish", backend.data(), config.workers,
                                        run.world().agents.size());
    const std::string timing = TextFormat("%d FPS / %s", state.fps, state.last_tick_ms
        ? TextFormat("%.2f / %.2f ms (avg / last)", state.mean_tick_ms, *state.last_tick_ms)
        : "Awaiting tick timing");
    if (caption) {
        const std::string line = load + "   |   " + timing;
        font.text(line.c_str(), (size.x - font.width(line.c_str(), ui_type::caption)) * .5F, ui_metrics::below_top_row,
                  ui_type::caption, interface_muted);
        return;
    }
    const auto panel = execution_bounds(size);
    const float top = panel.y;
    draw_panel(panel);
    const float x = panel.x + ui_metrics::panel_padding;
    font.text(load.c_str(), x, top + 7, ui_type::small);
    font.text(timing.c_str(), x, top + 27, ui_type::small, interface_muted);
}

constexpr const char* demo_keys = "F1 All keys   F2 Scenes   F4 Backend   F5 Growth   F6 Fish   F7 Depth";
constexpr float demo_bar_between = 20;  ///< Gap between the DEMO label and the shortcut list.

/// Shortcut list on the demo bar, with the fast-forward rate appended while it is above 1x.
std::string demo_bar_text(unsigned speed) {
    return speed > 1 ? std::string(demo_keys) + TextFormat("   SPEED %ux", speed) : std::string(demo_keys);
}

/// Demo shortcut bar, centred: in the (empty) top row of front pages, otherwise at the bottom margin.
Rectangle demo_bar_bounds(const UiFont& font, Vector2 size, bool top_row, unsigned speed) {
    constexpr float height = ui_metrics::top_row_height;
    const float width = 2 * ui_metrics::panel_padding + font.width("DEMO", ui_type::body) + demo_bar_between +
                        font.width(demo_bar_text(speed).c_str(), ui_type::small);
    return {(size.x - width) * .5F, top_row ? ui_metrics::top_row_y : size.y - ui_metrics::margin - height, width,
            height};
}

void draw_demo_bar(const UiFont& font, Vector2 size, bool top_row, unsigned speed) {
    const auto bar = demo_bar_bounds(font, size, top_row, speed);
    draw_panel(bar);
    const float x = bar.x + ui_metrics::panel_padding;
    font.text("DEMO", x, bar.y + 7, ui_type::body, violet);
    font.text(demo_bar_text(speed).c_str(), x + font.width("DEMO", ui_type::body) + demo_bar_between, bar.y + 8,
              ui_type::small);
}

/// Every demo-mode backdoor key with what it does, in the order the F1 panel lists them.
constexpr std::array<std::array<const char*, 2>, 13> demo_help_rows{{
    {"F1", "Show or hide this list"},
    {"F2", "Demo scenes, then 1-6 to pick one"},
    {"F3", "Hide or show the DEMO bar and dev panel"},
    {"F4", "Switch backend: grid, parallel, brute"},
    {"F5", "Level up now"},
    {"F6", "Add up to 5 fish to the school"},
    {"F7", "Jump to the next depth zone"},
    {"F8", "Start Frenzy now"},
    {"F9", "Refill stamina"},
    {"F10", "Fast-forward: 1x, 2x, 4x"},
    {"F12", "Leviathan to 1 HP: one more bite wins"},
    {"H / M", "Show hitboxes / mute"},
    {"F", "Full screen"},
}};

/// F1 panel listing every demo shortcut, centred on the canvas above the play view.
void draw_demo_help(const UiFont& font, Vector2 size) {
    constexpr float row = 26, width = 420, key_column = 70;
    const float height = 2 * ui_metrics::panel_padding + 34 + row * static_cast<float>(demo_help_rows.size());
    const Rectangle panel{(size.x - width) * .5F, (size.y - height) * .5F, width, height};
    draw_panel(panel);
    const float x = panel.x + ui_metrics::panel_padding;
    float y = panel.y + ui_metrics::panel_padding;
    font.text("DEMO KEYS", x, y, ui_type::large, violet);
    y += 34;
    for (const auto& [key, action] : demo_help_rows) {
        font.text(key, x, y, ui_type::body, violet);
        font.text(action, x + key_column, y, ui_type::body, interface_text);
        y += row;
    }
}

/// Whether the bottom-centre Leviathan panel is on screen for this boss state.
bool leviathan_warning_shown(const Agent& boss) {
    return boss.attack.phase == AttackPhase::windup ||
           (boss.attack.phase == AttackPhase::recovery && boss.attack.ticks > Simulation::lunge_recovery);
}

constexpr float leviathan_warning_height = 62;

Rectangle draw_leviathan_warning(const UiFont& font, const Agent& boss, Vector2 size, float bottom) {
    const bool charging = boss.attack.phase == AttackPhase::windup;
    const Color accent = charging ? ui_palette::ember : ui_palette::gold;
    const char* title = charging ? "LEVIATHAN CHARGING" : "LEVIATHAN MISSED";
    const char* detail = charging ? "Dash out of the attack path" : "Counterattack while it recovers";
    const float x = size.x * .5F;
    const float y = bottom - leviathan_warning_height;
    draw_panel({x - 169, y, 338, leviathan_warning_height}, interface_panel, accent);
    font.text(title, x - font.width(title, ui_type::large) * .5F, y + 7, ui_type::large, accent);
    font.text(detail, x - font.width(detail, ui_type::small) * .5F, y + 31, ui_type::small, interface_text);
    if (charging) {
        draw_meter({x - 154, y + 51, 308, 4},
                   1.0F - static_cast<float>(boss.attack.ticks) / Simulation::leviathan_windup, accent);
    }
    return {x - 169, y, 338, leviathan_warning_height};
}

void draw_game_menu(const UiFont& font, const Simulation& run, const ViewState& state) {
    switch (state.menu) {
    case Menu::paused: draw_pause_menu(font, run, state.pause, state.settings, state.mouse, state.fullscreen, state.time); break;
    case Menu::restart:
        draw_dialog(font, {300, 180, 360, 240}, "NEW RUN", "Restart?", "Your current school will be lost.");
        break;
    case Menu::quit:
        draw_dialog(font, {300, 180, 360, 240}, "LEAVE", "Quit game?", "Your current run will be lost.");
        break;
    case Menu::victory: draw_ending_card(font, run, true, state.time); break;
    case Menu::extinct: draw_ending_card(font, run, false, state.time); break;
    case Menu::demo:
        // Six 48 px rows from y 208 plus padding.
        draw_dialog(font, {253, 88, 454, 424}, "DEMO", "Demo scenes",
                    "Choose a preset  /  1-6   /   F2 or Esc to close");
        break;
    default: break;
    }
}

void frame_projection(int width, int height, Vector2 size) {
    rlViewport(0, 0, width, height);
    rlMatrixMode(RL_PROJECTION);
    rlLoadIdentity();
    rlOrtho(0, size.x, size.y, 0, 0, 1);
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
}

/// The shaken drawing camera plus the nearby boss, decided once per frame.
struct SceneCamera {
    Camera2D camera{};
    const Agent* boss = nullptr;
    bool near_boss = false;
};

SceneCamera scene_camera(const Simulation& run, Camera2D camera, const ViewState& state, const FrameLayout& frame) {
    SceneCamera scene;
    scene.camera = frame.world_camera(camera);
    scene.boss = state.leviathan ? run.find_agent(*state.leviathan) : nullptr;
    scene.near_boss = scene.boss && !run.game_over() &&
        length_squared(scene.boss->position - run.school_center()) < 750.0 * 750.0;
    float shake = state.settings.screen_shake ? state.shake : 0.0F;
    if (state.settings.screen_shake && scene.near_boss && scene.boss->attack.phase == AttackPhase::windup) {
        const float charge = 1.0F - static_cast<float>(scene.boss->attack.ticks) / Simulation::leviathan_windup;
        shake = std::max(shake, .40F + 1.25F * charge);
    }
    if (state.settings.screen_shake && scene.near_boss && scene.boss->attack.phase == AttackPhase::lunge && scene.boss->attack.ticks > 17) {
        shake = std::max(shake, 1.8F);
    }
    // Only the drawing camera shakes. The pointer always uses the stable camera.
    if (state.settings.screen_shake && state.menu == Menu::playing && state.punch > 0) {
        // Bite/loss/lunge punch: a few pixels of offset and about 1% zoom, render-only like the shake.
        const auto punch = punch_view(state.punch, state.time);
        scene.camera.offset.x += punch.dx;
        scene.camera.offset.y += punch.dy;
        scene.camera.zoom *= punch.zoom;
    }
    scene.camera.offset.x += 5.0F * shake * std::sin(state.time * 89.0F);
    scene.camera.offset.y += 4.0F * shake * std::cos(state.time * 111.0F);
    return scene;
}

/// Compose one full frame. `scene`/`pass` are null on front pages; `layers` is null when drawing directly.
void draw_scene(const UiFont& font, const Simulation& run, const ViewState& state, const FrameLayout& frame,
                const SceneCamera* scene, WorldPass* pass, PostFx* layers, const HitParticles& hits) {
    frame_projection(frame.width, frame.height, frame.size);
    ClearBackground(interface_ink);
    const bool front = is_front_page(state.menu);
    // In demo mode F3 hides the DEMO bar and developer panel together; elsewhere F3 drives the panel.
    const bool demo_hud = state.demo && state.demo_hud;
    const bool execution_panel = state.demo ? state.demo_hud : state.developer_info;
    if (!front && scene && pass) {
        if (layers) {
            const Vector2 pixels{static_cast<float>(frame.width), static_cast<float>(frame.height)};
            frame_projection(frame.width, frame.height, pixels);
            layers->composite({pass->view, state.time, pass->depth, state.settings.brightness});
            frame_projection(frame.width, frame.height, frame.size);
        } else {
            draw_world(font, run, state, frame.size, *pass, hits);
        }
        UiZones zones;
        draw_world_overlay(font, run, state, frame.size, *pass, zones);
        if (state.menu == Menu::playing && !run.game_over()) {
            // Bottom-centre stack, upwards from the demo bar: Leviathan warning, then banner or hint.
            float bottom = frame.size.y - (demo_hud ? ui_metrics::demo_bar_space : ui_metrics::margin);
            if (scene->near_boss && leviathan_warning_shown(*scene->boss)) {
                zones.add(draw_leviathan_warning(font, *scene->boss, frame.size, bottom));
                bottom -= leviathan_warning_height + ui_metrics::stack_gap;
            }
            // The level-up banner uses the same slot, so a hint waits until it is gone.
            if (state.banner.active()) {
                zones.add(draw_level_banner(font, state.banner, frame.size.x, bottom, state.time));
            } else {
                zones.add(draw_guide_hint(font, state.hint, frame.size, bottom));
            }
        }
        if (demo_hud) zones.add(demo_bar_bounds(font, frame.size, false, state.demo_speed));
        if (execution_panel && !is_modal(state.menu)) zones.add(execution_bounds(frame.size));
        draw_world_markers(font, run, state, frame.size, *pass, zones);
        if (state.developer_info && !state.demo && !is_modal(state.menu)) {
            draw_execution_info(font, run, state, frame.size);
        }
        if (is_modal(state.menu)) DrawRectangleRec({0, 0, frame.size.x, frame.size.y}, Fade(interface_ink, .74F));
    }

    rlPushMatrix();
    const Vector2 origin = frame.menu_origin_for(state.menu, state.demo, run);
    rlTranslatef(origin.x, origin.y, 0);
    if (front) {
        draw_front_page(font, state.menu, state.time, state.audio_status,
                        {-frame.menu_origin.x, -frame.menu_origin.y, frame.size.x, frame.size.y});
    } else {
        draw_game_menu(font, run, state);
    }
    draw_buttons(font, layout(state.menu, run), state.mouse);
    rlPopMatrix();
    if (demo_hud) {
        if (!is_modal(state.menu)) draw_execution_info(font, run, state, frame.size, front);
        draw_demo_bar(font, frame.size, front, state.demo_speed);
    }
    if (state.demo) {
        if (state.demo_help && !front && !is_modal(state.menu)) draw_demo_help(font, frame.size);
    }
}

}  // namespace

FrameLayout frame_layout(int width, int height) {
    width = std::max(1, width);
    height = std::max(1, height);
    const float scale = std::min(static_cast<float>(width) / canvas_width,
                                 static_cast<float>(height) / canvas_height);
    const Vector2 size{width / scale, height / scale};
    return {width, height, size, {(size.x - canvas_width) * .5F, (size.y - canvas_height) * .5F}};
}

Vector2 FrameLayout::mouse_position(Vector2 point, Vector2 window_size) const {
    // Convert client coordinates (points on macOS, pixels on Windows) to the layout.
    return {point.x * (size.x / window_size.x), point.y * (size.y / window_size.y)};
}

Vector2 FrameLayout::menu_origin_for(Menu menu, bool demo, const Simulation& run) const {
    // The in-game pause button belongs to the HUD: anchored to the window, not to the centred canvas.
    if (menu == Menu::playing) return {};
    Vector2 origin = menu_origin;
    if (menu == Menu::paused || menu == Menu::victory || menu == Menu::extinct) {
        // Centre the content-sized card between the top margin and the margin or demo bar.
        const float limit = size.y - (demo ? ui_metrics::demo_bar_space : ui_metrics::margin);
        const float card_bottom = card_floor(menu, run) + ui_metrics::card_padding;
        origin.y = (ui_metrics::margin + limit - ui_metrics::card_y - card_bottom) * .5F;
    }
    return origin;
}

Camera2D FrameLayout::world_camera(Camera2D camera) const {
    camera.offset = {size.x * .5F, size.y * .5F};
    // Preserve the original view at 8:5, with extra ocean at other aspect ratios.
    // Cap that extra view so very wide or very tall windows still show distinct fish.
    camera.zoom *= std::max({1.0F, size.x / 1440.0F, size.y / 1000.0F});
    return camera;
}

FrameRenderer::~FrameRenderer() {
    if (impact_.id) UnloadRenderTexture(impact_);
}

void FrameRenderer::draw(const UiFont& font, const Simulation& run, Camera2D camera, const ViewState& state,
                         const FrameLayout& frame) {
    if (impact_.texture.width != frame.width || impact_.texture.height != frame.height) {
        if (impact_.id) UnloadRenderTexture(impact_);
        impact_ = {};
        impact_valid_ = false;
    }
    const bool replay = impact_valid_ && !state.capture_impact && state.hold_picture;
    std::optional<SceneCamera> scene;
    std::optional<WorldPass> pass;
    PostFx* layers = nullptr;
    if (!is_front_page(state.menu) && !replay) {
        scene = scene_camera(run, camera, state, frame);
        pass = world_pass(run, scene->camera, frame.size);
        pass->pixels_per_unit = scene->camera.zoom * static_cast<float>(frame.width) / frame.size.x;
        hits_.observe(run, state.time, pass->view);
        if (postfx_.prepare(frame.width, frame.height)) {
            layers = &postfx_;
            postfx_.begin_color();
            frame_projection(postfx_.layer_width(), postfx_.layer_height(), frame.size);
            draw_world(font, run, state, frame.size, *pass, hits_);
            postfx_.end_color();
            postfx_.begin_glow();
            frame_projection(postfx_.layer_width(), postfx_.layer_height(), frame.size);
            draw_world_glow(font, run, state, *pass);
            postfx_.end_glow();
        }
    }
    const auto compose = [&] {
        draw_scene(font, run, state, frame, scene ? &*scene : nullptr, pass ? &*pass : nullptr, layers, hits_);
    };
    if (state.capture_impact) {
        if (!impact_.id) impact_ = LoadRenderTexture(frame.width, frame.height);
        impact_valid_ = IsRenderTextureValid(impact_);
        if (impact_valid_) {
            BeginTextureMode(impact_);
            compose();
            EndTextureMode();
        }
    }

    BeginDrawing();
    if (impact_valid_ && (state.capture_impact || state.hold_picture)) {
        // Reuse the impact frame at exactly one framebuffer pixel per texel.
        frame_projection(frame.width, frame.height, {static_cast<float>(frame.width),
                                                     static_cast<float>(frame.height)});
        rlDisableColorBlend();
        DrawTextureRec(impact_.texture, {0, 0, static_cast<float>(frame.width), -static_cast<float>(frame.height)},
                       {}, WHITE);
        rlDrawRenderBatchActive();
        rlEnableColorBlend();
    } else {
        impact_valid_ = false;
        compose();
    }
    EndDrawing();
}

}  // namespace abyss
