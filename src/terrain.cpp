#include "terrain.hpp"

#include "abyss/basin.hpp"
#include "prop_art.hpp"

#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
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
    /// Unit normal into the rock at each edge point, continuous along the whole outline (so two faces
    /// agree where they meet); {0, 0} at break markers.
    std::vector<Vec2> inward{};
};

/// Depth where a side wall meets the abyss floor: the first sampled depth whose wall point lies
/// below the floor under it (the wall continues inside the rock from there).
float junction_depth(const World& world, bool left) {
    for (float y = world.size.y * .85F; y < world.size.y; y += 10.0F) {
        const auto span = basin_span(world, y);
        const float x = left ? span.left : span.right;
        if (y >= basin_floor(world, x)) return y;
    }
    return world.size.y;
}

/// How far (world units) each face's rock fill reaches from its edge toward solid rock.
constexpr float rock_reach = 9000;

/// Fixed arc-length parameter along the whole basin outline (left wall down, floor across, right wall
/// up), measured once on a fine fixed grid from the waterline. The edge wobble is keyed to it, so the
/// rock keeps its shape whatever part of the world is in view and however coarsely it is sampled.
class OutlineLength {
public:
    explicit OutlineLength(const World& world)
        : left_join_(junction_depth(world, true)), right_join_(junction_depth(world, false)),
          left_end_(basin_span(world, left_join_).left), right_end_(basin_span(world, right_join_).right) {
        Vec2 previous{basin_span(world, 0).left, 0};
        float travelled = 0;
        const auto walk = [&](Vec2 point) {
            travelled += std::sqrt(static_cast<float>(length_squared(point - previous)));
            previous = point;
            return travelled;
        };
        for (float y = 0; y <= left_join_; y += fine) left_.push_back(walk({basin_span(world, y).left, y}));
        walk({left_end_, left_join_});
        for (float x = left_end_; x <= right_end_; x += fine) floor_.push_back(walk({x, basin_floor(world, x)}));
        walk({right_end_, right_join_});
        for (float y = right_join_; y >= 0; y -= fine) right_.push_back(walk({basin_span(world, y).right, y}));
        right_top_ = travelled;
    }

    [[nodiscard]] float left_join() const { return left_join_; }
    [[nodiscard]] float right_join() const { return right_join_; }
    [[nodiscard]] float left_end() const { return left_end_; }
    [[nodiscard]] float right_end() const { return right_end_; }

    /// Arc length at a left-wall point of depth `y`; above the waterline the wall rises straight up.
    [[nodiscard]] float left_wall(float y) const { return y < 0 ? y : sample(left_, y / fine); }
    /// Arc length at a floor point at world `x`.
    [[nodiscard]] float floor(float x) const { return sample(floor_, (x - left_end_) / fine); }
    /// Arc length at a right-wall point of depth `y`.
    [[nodiscard]] float right_wall(float y) const {
        return y < 0 ? right_top_ - y : sample(right_, (right_join_ - y) / fine);
    }

private:
    static constexpr float fine = 4;

    static float sample(const std::vector<float>& table, float at) {
        if (table.empty()) return 0;
        const float clamped = std::clamp(at, 0.0F, static_cast<float>(table.size() - 1));
        const auto i = static_cast<std::size_t>(clamped);
        const auto j = std::min(i + 1, table.size() - 1);
        return table[i] + (table[j] - table[i]) * (clamped - static_cast<float>(i));
    }

    float left_join_, right_join_, left_end_, right_end_;
    float right_top_ = 0;
    std::vector<float> left_, floor_, right_;
};

/// The outline parameter for this world, rebuilt only when the world's size changes (the basin
/// layout is fixed, so its size identifies it).
const OutlineLength& outline_length(const World& world) {
    static Vec2 cached_size{-1, -1};
    static std::optional<OutlineLength> cached;
    if (!cached || cached_size.x != world.size.x || cached_size.y != world.size.y) {
        cached.emplace(world);
        cached_size = world.size;
    }
    return *cached;
}

/// Sample the visible rock boundary that can touch a world rectangle as three faces (left wall,
/// abyss floor, right wall) joined into one continuous outline. The visible edge wobbles along
/// the outline's normal by an arc-length noise, so bends and the wall-floor seams stay smooth.
/// `step` is the sampling distance in world units; keep it independent of the camera zoom so the
/// sample points (and with them the drawn silhouette) stay put while the camera eases.
std::array<Face, 3> faces(const World& world, Rectangle region, float step, std::uint32_t seed, float amp) {
    std::array<Face, 3> out{Face{{}, {-1, 0}}, Face{{}, {0, 1}}, Face{{}, {1, 0}}};
    const auto& length = outline_length(world);
    const float left_join = length.left_join(), right_join = length.right_join();
    const auto left_end = length.left_end(), right_end = length.right_end();
    // Walls continue above the surface line so no layer shows a horizontal cut there.
    const float top = std::min(region.y - step, -step);
    std::vector<Vec2> chain;
    std::vector<float> along;
    std::array<std::size_t, 2> joins{};
    for (float y = std::floor(top / step) * step; y < left_join; y += step) {
        chain.push_back({basin_span(world, y).left, y});
        along.push_back(length.left_wall(y));
    }
    chain.push_back({left_end, left_join});
    along.push_back(length.floor(left_end));
    joins[0] = chain.size() - 1;
    for (float x = std::floor(left_end / step) * step + step; x < right_end; x += step) {
        chain.push_back({x, basin_floor(world, x)});
        along.push_back(length.floor(x));
    }
    chain.push_back({right_end, right_join});
    along.push_back(length.right_wall(right_join));
    joins[1] = chain.size() - 1;
    for (float y = std::floor(right_join / step) * step; y >= top; y -= step) {
        if (y >= right_join) continue;
        chain.push_back({basin_span(world, y).right, y});
        along.push_back(length.right_wall(y));
    }
    // Arc-length noise along the outline's normal: one continuous wobble across all three faces.
    std::vector<Vec2> edge(chain.size()), inward(chain.size());
    for (std::size_t i = 0; i < chain.size(); ++i) {
        const auto before = chain[i == 0 ? 0 : i - 1], after = chain[i + 1 < chain.size() ? i + 1 : i];
        Vec2 tangent = after - before;
        const float tangent_length = std::sqrt(static_cast<float>(length_squared(tangent)));
        tangent = tangent_length > 0 ? tangent * (1 / tangent_length) : Vec2{0, 1};
        // The outline runs down the left wall, across the floor and up the right wall, so this
        // normal always points into the rock.
        const Vec2 normal{-tangent.y, tangent.x};
        inward[i] = normal;
        edge[i] = chain[i] + normal * (rough(along[i] / amp, seed) * .6F * amp);
    }
    const float margin = 120 * amp;
    const Rectangle grown{region.x - margin, region.y - margin, region.width + 2 * margin, region.height + 2 * margin};
    // A segment matters when the rock it fills (edge pushed `rock_reach` toward solid rock) can reach
    // the region, not only when the edge itself does: a wall bending out of view still fills the view.
    const auto visible = [&](Vec2 a, Vec2 b, Vec2 into) {
        const Vec2 reach = into * rock_reach;
        const float min_x = std::min({a.x, b.x, a.x + reach.x, b.x + reach.x});
        const float max_x = std::max({a.x, b.x, a.x + reach.x, b.x + reach.x});
        const float min_y = std::min({a.y, b.y, a.y + reach.y, b.y + reach.y});
        const float max_y = std::max({a.y, b.y, a.y + reach.y, b.y + reach.y});
        return max_x >= grown.x && min_x <= grown.x + grown.width && max_y >= grown.y &&
               min_y <= grown.y + grown.height;
    };
    const auto take = [&](std::size_t first, std::size_t last, Face& face) {
        for (std::size_t i = first; i <= last; ++i) {
            const bool near = (i > first && visible(edge[i - 1], edge[i], face.into_rock)) ||
                              (i < last && visible(edge[i], edge[i + 1], face.into_rock));
            if (near) {
                face.edge.push_back(edge[i]);
                face.inward.push_back(inward[i]);
            } else if (!face.edge.empty() && face.edge.back().x != -1e30F) {
                face.edge.push_back({-1e30F, 0});  // break
                face.inward.push_back({0, 0});
            }
        }
    };
    take(0, joins[0], out[0]);
    take(joins[0], joins[1], out[1]);
    take(joins[1], edge.size() - 1, out[2]);
    // Below each junction the side wall runs straight down inside the rock, closing the corner.
    const auto same = [](Vec2 a, Vec2 b) { return a.x == b.x && a.y == b.y; };
    if (!out[0].edge.empty() && same(out[0].edge.back(), edge[joins[0]])) {
        out[0].edge.push_back({edge[joins[0]].x, world.size.y + 9000});
        out[0].inward.push_back(out[0].into_rock);
    }
    if (!out[2].edge.empty() && same(out[2].edge.front(), edge[joins[1]])) {
        out[2].edge.insert(out[2].edge.begin(), {edge[joins[1]].x, world.size.y + 9000});
        out[2].inward.insert(out[2].inward.begin(), out[2].into_rock);
    }
    return out;
}

struct RockPaint {
    Color edge;       ///< Colour at the lit face.
    Color body;       ///< Colour deep inside the rock.
    Color rim;        ///< Highlight along upward-facing edges.
    float rim_width;  ///< Highlight thickness in drawing units.
    float depth_fade; ///< Rock body depth (drawing units) over which edge fades to body.
};

bool is_break(Vec2 p) { return p.x == -1e30F; }

/// The closing segment below a wall-floor junction runs straight down inside the rock: never lit.
bool buried(Vec2 a, Vec2 b) { return std::abs(b.y - a.y) > 5000; }

/// Solid rock behind one face: from the end of the lit band out to `far` toward solid rock (and the
/// whole of any buried closing segment), all in the body colour.
void fill_body(const Face& face, const Projection& project, const RockPaint& paint, float far) {
    const auto& edge = face.edge;
    const float fade = paint.depth_fade / project.scale;
    const Vec2 deep = face.into_rock * far;
    for (std::size_t i = 1; i < edge.size(); ++i) {
        const auto a = edge[i - 1], b = edge[i];
        if (is_break(a) || is_break(b)) continue;
        const auto fa = project(a + deep), fb = project(b + deep);
        const bool closing = buried(a, b);
        const auto ma = closing ? project(a) : project(a + face.inward[i - 1] * fade);
        const auto mb = closing ? project(b) : project(b + face.inward[i] * fade);
        triangle(ma, paint.body, mb, paint.body, fb, paint.body);
        triangle(ma, paint.body, fb, paint.body, fa, paint.body);
    }
}

/// The lit band just inside one face's edge, fading from the edge colour to the body colour. It runs
/// along each point's outline normal into the rock (shared by both segments, and by both faces at a
/// wall-floor join), so it keeps one thickness along slopes and around corners.
void fill_band(const Face& face, const Projection& project, const RockPaint& paint) {
    const auto& edge = face.edge;
    const float fade = paint.depth_fade / project.scale;
    for (std::size_t i = 1; i < edge.size(); ++i) {
        const auto a = edge[i - 1], b = edge[i];
        if (is_break(a) || is_break(b) || buried(a, b)) continue;
        const auto pa = project(a), pb = project(b);
        const auto ma = project(a + face.inward[i - 1] * fade), mb = project(b + face.inward[i] * fade);
        triangle(pa, paint.edge, pb, paint.edge, mb, paint.body);
        triangle(pa, paint.edge, mb, paint.body, ma, paint.body);
    }
}

/// Stroke the lit rim along one face's upward-facing edges.
void draw_rim(const Face& face, const Projection& project, const RockPaint& paint, const TerrainLight* light) {
    if (paint.rim.a == 0) return;
    for (std::size_t i = 1; i < face.edge.size(); ++i) {
        const auto a = face.edge[i - 1], b = face.edge[i];
        if (is_break(a) || is_break(b)) continue;
        if (buried(a, b)) continue;  // closing segment buried in the rock: no rim
        Vec2 d = b - a;
        const float length = std::sqrt(static_cast<float>(length_squared(d)));
        if (length <= 0) continue;
        d = d * (1 / length);
        // Normal toward open water (away from the rock); upward-facing edges catch light from above.
        Vec2 n{-d.y, d.x};
        if (n.x * face.into_rock.x + n.y * face.into_rock.y > 0) n = n * -1.0F;
        // Only light-facing (upward) edges get a rim; it tapers to nothing as the edge turns away.
        const float up = std::clamp(-n.y, 0.0F, 1.0F);
        float lit = smooth01(.30F, .95F, up);
        if (light && light->darkness > 0) {
            const auto mid = (a + b) * .5F;
            const auto distance = static_cast<float>(length_squared(mid - light->center));
            lit *= 1 - light->darkness * .85F * smooth01(light->range * light->range * .35F,
                                                         light->range * light->range * 1.6F, distance);
        }
        if (lit < .05F) continue;
        DrawLineEx(project(a), project(b), paint.rim_width * lit, Fade(paint.rim, lit * paint.rim.a / 255.0F));
    }
}

/// Fill and rim one layer's three faces. Every face's body goes down before any lit band, so no
/// face's solid fill covers the band of the face it joins at a wall-floor corner.
void draw_faces(const std::array<Face, 3>& outline, const Projection& project, const RockPaint& paint, float far,
                const TerrainLight* light) {
    rlBegin(RL_TRIANGLES);
    for (const auto& face : outline) fill_body(face, project, paint, far);
    for (const auto& face : outline) fill_band(face, project, paint);
    rlEnd();
    for (const auto& face : outline) draw_rim(face, project, paint, light);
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

/// Distant reef mounds for the sunlit shallows: rounded knobby crests, only slightly darker than the
/// water, so the opening has depth while food and the school stay the brightest things. They fade out near
/// the real basin walls so the true boundary stays the only crisp dark edge there.
static void draw_distant_reefs(const World& world, Vector2 size, Vec2 centre, float zoom, float depth,
                               const Color& water) {
    const float presence = 1 - smooth01(.12F, .30F, depth);
    if (presence <= 0) return;
    struct Reef { float parallax, base, height, sink; std::uint32_t seed; };
    constexpr std::array reefs{Reef{.14F, .76F, .34F, .30F, 61}, Reef{.27F, .91F, .33F, .50F, 83}};
    for (const auto& reef : reefs) {
        const float scale = zoom * reef.parallax;
        const Color colour = mix(water, Color{9, 52, 70, 255}, reef.sink);
        constexpr float step = 8;
        const auto top_at = [&](float sx) {
            const float wx = centre.x + (sx - size.x * .5F) / scale;
            const float broad = noise(wx / 620, reef.seed);
            const float mound = std::sqrt(std::max(0.0F, noise(wx / 210, reef.seed + 5)));
            const float knob = std::abs(noise(wx / 58, reef.seed + 9));
            return size.y * (reef.base - reef.height * (.35F + .30F * broad + .42F * mound + .13F * knob * mound));
        };
        // 1 in open water, 0 at or beyond the near rock (screen point mapped back through the world camera).
        const auto open = [&](float sx, float sy) {
            const float wx = centre.x + (sx - size.x * .5F) / zoom;
            const auto span = basin_span(world, std::clamp(centre.y + (sy - size.y * .5F) / zoom, 0.0F, world.size.y));
            return smooth01(30, 300, std::min(wx - span.left, span.right - wx));
        };
        rlBegin(RL_TRIANGLES);
        for (float x = 0; x < size.x; x += step) {
            const float ya = top_at(x), yb = top_at(x + step);
            const Color top_a = Fade(colour, presence * .78F * open(x, ya));
            const Color top_b = Fade(colour, presence * .78F * open(x + step, yb));
            const Color low_a = Fade(colour, presence * .95F * open(x, size.y));
            const Color low_b = Fade(colour, presence * .95F * open(x + step, size.y));
            triangle({x, ya}, top_a, {x + step, yb}, top_b, {x + step, size.y}, low_b);
            triangle({x, ya}, top_a, {x + step, size.y}, low_b, {x, size.y}, low_a);
        }
        rlEnd();
    }
}

/// Fog-distant ridge and pillar silhouettes for the zones above midnight, which otherwise show only
/// flat water. Brightness sits a few percent above the water so they read as far away.
static void draw_distant_ridges(Vector2 size, Vec2 centre, float zoom, float depth, const Color& water) {
    const float presence = smooth01(.12F, .30F, depth) * (1 - smooth01(.52F, .68F, depth));
    if (presence <= 0) return;
    struct Ridge { float parallax, base, height, lift; std::uint32_t seed; };
    constexpr std::array ridges{Ridge{.12F, .74F, .36F, .09F, 31}, Ridge{.22F, .86F, .40F, .12F, 47}};
    for (const auto& ridge : ridges) {
        const float scale = zoom * ridge.parallax;
        const Color colour = mix(water, Color{60, 120, 150, 255}, ridge.lift);
        constexpr float step = 14;
        const float base = size.y * ridge.base + size.y * .10F * (1 - depth);
        const auto top_at = [&](float sx) {
            const float wx = centre.x + (sx - size.x * .5F) / scale;
            const float broad = noise(wx / 900, ridge.seed);
            const float pillar = std::max(0.0F, noise(wx / 260, ridge.seed + 5) - .15F);
            return base - size.y * ridge.height * (.35F + .25F * broad + 1.1F * pillar * pillar);
        };
        rlBegin(RL_TRIANGLES);
        for (float x = 0; x < size.x; x += step) {
            const float ya = top_at(x), yb = top_at(x + step);
            const Color top = Fade(colour, presence * .80F), bottom = Fade(colour, presence * .95F);
            triangle({x, ya}, top, {x + step, yb}, top, {x + step, size.y}, bottom);
            triangle({x, ya}, top, {x + step, size.y}, bottom, {x, size.y}, bottom);
        }
        rlEnd();
    }
}

bool draw_terrain_backdrop(const World& world, Rectangle view, Vector2 size) {
    if (!world.basin) return false;
    const float zoom = size.x / view.width;
    const Vec2 centre{view.x + view.width * .5F, view.y + view.height * .5F};
    const float depth = centre.y / world.size.y;
    // Water colour as drawn by the renderer (sea_light to sea_twilight), used to key the ridges.
    const Color water = mix(Color{24, 86, 101, 255}, Color{18, 39, 72, 255}, smooth01(.04F, .31F, depth));
    draw_distant_ridges(size, centre, zoom, depth, water);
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
        const RockPaint paint{edge, scaled(edge, .82F), scaled(edge, 1.12F), 1.6F, 40};
        // Far layers get proportionally larger wobble so they do not look ruler-straight when shrunk.
        // The sampling step follows the layer, not the camera zoom, so the silhouette holds still.
        draw_faces(faces(world, region, 30 / layer.parallax, layer.seed, 1 / layer.parallax), project, paint,
                   rock_reach, nullptr);
        draw_layer_props(world, project, region, layer.parallax, edge);
    }
    // After the far canyon walls, whose flat fill would otherwise cover most of the reef.
    draw_distant_reefs(world, size, centre, zoom, depth, water);
    return true;
}

bool draw_terrain(const World& world, Rectangle view, const TerrainLight& light, float time) {
    (void)time;
    if (!world.basin) return false;
    const float depth = (view.y + view.height * .5F) / world.size.y;
    // Near rock is darker than the water at every depth, with a cool lit rim along its crest.
    const Color edge = by_depth(depth, {18, 56, 66, 255}, {9, 22, 36, 255}, {9, 22, 29, 255});
    const RockPaint paint{edge, scaled(edge, .30F), by_depth(depth, {58, 112, 112, 255}, {32, 58, 82, 255},
                                                             {34, 74, 80, 255}),
                          3.0F, 110};
    const Projection identity{};
    // A fixed step: tying it to the view width resampled the rock every frame while the camera zoom eased.
    constexpr float step = 24;
    draw_faces(faces(world, view, step, 7, 1), identity, paint, rock_reach, &light);
    return true;
}

}  // namespace abyss
