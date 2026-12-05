#include "creature_art.hpp"

#include "creature_rig.hpp"
#include "embedded_assets.hpp"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace abyss {
namespace {

// Where the normalized sprite (x 0..1 tail to nose, y centred on the sprite bounding box, in sprite widths)
// sits on the body, in body-size units. The collision capsule runs from -0.38 to 0.57 with radius 0.58 and
// the mouth circle sits at 1.02 (src/geometry.cpp), so noses end near 1.0; tails follow the procedural
// profiles in creatures.cpp. center_y is the sprite y that lands on the body axis: 0 for fish, the bell
// base for the jellyfish and the root of the head for the octopus (upright forms hang from their position).
struct Fit {
    float left, right;
    bool upright = false;
    float center_y = 0;
};
constexpr std::array<Fit, static_cast<std::size_t>(Species::count)> fits{{
    {-1.60F, 1.03F},                 // player
    {-1.61F, 1.05F},                 // shoal
    {-1.49F, 1.60F},                 // shrimp (antennae reach past the mouth circle)
    {-1.32F, .96F},                  // puffer
    {-1.92F, 1.20F, false, .02F},    // shallow_hunter
    {-1.53F, .85F},                  // lanternfish
    {-.825F, .825F, true, -.40F},    // jellyfish: bell above the position, tentacles hang below
    {-1.05F, 1.80F},                 // squid: mantle behind the position, arms reach forward
    {-1.95F, 1.15F},                 // barracuda
    {-1.42F, 1.15F, false, .12F},    // angler: raised so the lure bulb nears angler_lure()
    {-2.46F, .95F},                  // gulper
    {-1.25F, 1.25F, true, -.18F},    // octopus: head above the position, arms spread below
    {-2.07F, 1.02F, false, .03F},    // leviathan
}};

class Reader {
public:
    explicit Reader(std::span<const unsigned char> bytes) : bytes_(bytes) {}
    template <class T> bool read(T& value) {
        if (offset_ + sizeof(T) > bytes_.size()) return false;
        std::memcpy(&value, bytes_.data() + offset_, sizeof(T));
        offset_ += sizeof(T);
        return true;
    }
    template <class T> bool read(std::vector<T>& values, std::size_t count) {
        if (offset_ + count * sizeof(T) > bytes_.size()) return false;
        values.resize(count);
        std::memcpy(values.data(), bytes_.data() + offset_, count * sizeof(T));
        offset_ += count * sizeof(T);
        return true;
    }

private:
    std::span<const unsigned char> bytes_;
    std::size_t offset_ = 0;
};

struct Pose {
    Vector2 origin;
    Vec2 forward, down;
    float size;
    Fit fit;
    float width;  // body units covered by the sprite width

    [[nodiscard]] Vector2 place(float bx, float by) const {
        return {origin.x + (forward.x * bx + down.x * by) * size, origin.y + (forward.y * bx + down.y * by) * size};
    }
    /// World position of a (rig-deformed) normalized sprite coordinate.
    [[nodiscard]] Vector2 place_sprite(Vector2 q) const {
        return place(fit.left + q.x * width, (q.y - fit.center_y) * width);
    }
};

Pose pose_of(const Agent& fish, float scale) {
    const auto fit = fits[static_cast<std::size_t>(fish.species)];
    const Vec2 forward = fit.upright ? Vec2{1, 0} : fish.facing;
    const Vec2 down = fit.upright ? Vec2{0, 1} : Vec2{-fish.facing.y, fish.facing.x} * (fish.facing.x < 0 ? -1.0F : 1.0F);
    return {{fish.position.x, fish.position.y}, forward, down, fish.body_size * scale, fit, fit.right - fit.left};
}

}  // namespace

namespace {

/// Read one level (polygon table, vertices, indices); false on any inconsistency.
template <class Level, class Polygon>
bool read_level(Reader& in, Level& level) {
    std::uint32_t polygons = 0, vertices = 0, indices = 0;
    if (!in.read(polygons) || !in.read(vertices) || !in.read(indices)) return false;
    // Every polygon record is at least 12 bytes: refuse absurd counts before allocating.
    if (polygons > (1U << 20) || vertices > (1U << 24) || indices > (1U << 24)) return false;
    level.polygons.resize(polygons);
    std::uint32_t first_vertex = 0, first_index = 0;
    for (auto& polygon : level.polygons) {
        std::uint8_t rgbf[4]{};
        std::uint32_t vertex_count = 0, index_count = 0;
        if (!in.read(rgbf) || !in.read(vertex_count) || !in.read(index_count)) return false;
        if (rgbf[3] > 3 || index_count % 3 != 0 || vertex_count > 65535) return false;
        polygon.color = {rgbf[0], rgbf[1], rgbf[2], 255};
        polygon.emissive = (rgbf[3] & 1) != 0;
        polygon.outline = (rgbf[3] & 2) != 0;
        polygon.first_vertex = first_vertex;
        polygon.vertex_count = vertex_count;
        polygon.first_index = first_index;
        polygon.index_count = index_count;
        first_vertex += vertex_count;
        first_index += index_count;
    }
    if (first_vertex != vertices || first_index != indices) return false;
    std::vector<float> coordinates;
    if (!in.read(coordinates, std::size_t{vertices} * 2) || !in.read(level.indices, indices)) return false;
    level.vertices.resize(vertices);
    for (std::uint32_t v = 0; v < vertices; ++v) level.vertices[v] = {coordinates[2 * v], coordinates[2 * v + 1]};
    for (const auto& polygon : level.polygons) {
        for (std::uint32_t i = 0; i < polygon.index_count; ++i) {
            if (level.indices[polygon.first_index + i] >= polygon.vertex_count) return false;
        }
    }
    return true;
}

}  // namespace

bool CreatureArt::load(std::span<const unsigned char> bytes) {
    Reader in(bytes);
    char magic[4]{};
    std::uint32_t version = 0, count = 0;
    if (!in.read(magic) || std::memcmp(magic, "ABSP", 4) != 0 || !in.read(version) || version != 2 || !in.read(count)) {
        return false;
    }
    decltype(sprites_) loaded{};
    for (std::uint32_t s = 0; s < count; ++s) {
        std::uint32_t species = 0;
        float aspect = 1, eye_x = 0, eye_y = 0;
        std::uint8_t has_eye = 0;
        if (!in.read(species) || species >= loaded.size() || !in.read(aspect) || !in.read(has_eye) || !in.read(eye_x) ||
            !in.read(eye_y)) {
            return false;
        }
        auto& sprite = loaded[species];
        sprite.present = true;
        sprite.aspect = aspect;
        if (has_eye) sprite.eye = Vector2{eye_x, eye_y};
        for (auto& level : sprite.levels) {
            if (!read_level<Level, Polygon>(in, level)) return false;
        }
    }
    sprites_ = std::move(loaded);
    return true;
}

void CreatureArt::set_pixels_per_unit(float pixels) { pixels_per_unit_ = pixels > 0 ? pixels : 0; }

bool CreatureArt::has(Species species) const { return sprites_[static_cast<std::size_t>(species)].present; }

std::optional<Vector2> CreatureArt::eye(const Agent& fish) const {
    const auto& sprite = sprites_[static_cast<std::size_t>(fish.species)];
    if (!sprite.present || !sprite.eye) return std::nullopt;
    const auto pose = pose_of(fish, 1);
    return pose.place_sprite(*sprite.eye);
}

std::optional<Vector2> CreatureArt::lure(const Agent& fish, float time) const {
    const auto& sprite = sprites_[static_cast<std::size_t>(fish.species)];
    if (!sprite.present) return std::nullopt;
    const auto pose = pose_of(fish, 1);
    const CreatureRig rig(fish, time, pose.fit.upright, pose.width);
    const auto bulb = rig.lure_bulb();
    if (!bulb) return std::nullopt;
    return pose.place_sprite(*bulb);
}

void CreatureArt::draw(const Agent& fish, float time, const ArtStyle& style) const {
    const auto& entry = sprites_[static_cast<std::size_t>(fish.species)];
    if (!entry.present || style.opacity <= 0) return;
    const auto pose = pose_of(fish, style.scale);
    // Level of detail: physical pixels covered by the body length (unknown scale = full).
    const bool small = pixels_per_unit_ > 0 && pose.size * pose.width * pixels_per_unit_ < lite_below_pixels;
    const Level& sprite = entry.levels[small ? lite : full];
    const CreatureRig rig(fish, time, pose.fit.upright, pose.width);

    // Transform every vertex once; polygons then index into this scratch list.
    thread_local std::vector<Vector2> placed;
    placed.resize(sprite.vertices.size());
    for (std::size_t v = 0; v < sprite.vertices.size(); ++v) {
        const auto posed = rig.deform(sprite.vertices[v]);
        placed[v] = pose.place_sprite(posed);
    }

    const Color dark{12, 24, 36, 255};
    const float opacity = std::clamp(style.opacity, 0.0F, 1.0F);
    if (style.paint == Paint::natural) {
        // Mouth interior: a dark wedge between the lips, behind the body so only the gap shows it.
        if (const auto mouth = rig.mouth()) {
            Color inside = ColorLerp(Color{12, 4, 8, 255}, Color{3, 1, 3, 255}, style.shade);
            inside = ColorLerp(inside, style.fade, 1 - opacity);
            const auto hinge = pose.place_sprite(mouth->hinge);
            rlCheckRenderBatchLimit(3 * (CreatureRig::Mouth::count - 1));
            rlBegin(RL_TRIANGLES);
            rlColor4ub(inside.r, inside.g, inside.b, 255);
            for (int i = 0; i + 1 < CreatureRig::Mouth::count; ++i) {
                const auto a = pose.place_sprite(mouth->points[static_cast<std::size_t>(i)]);
                auto b = pose.place_sprite(mouth->points[static_cast<std::size_t>(i) + 1]);
                auto c = hinge;
                auto d = a;
                if ((b.x - d.x) * (c.y - d.y) - (b.y - d.y) * (c.x - d.x) > 0) std::swap(b, c);
                rlVertex2f(d.x, d.y);
                rlVertex2f(b.x, b.y);
                rlVertex2f(c.x, c.y);
            }
            rlEnd();
        }
    }
    const bool has_outline = std::ranges::any_of(sprite.polygons, &Polygon::outline);
    // Which polygons this paint mode draws.
    const auto drawn = [&](const Polygon& polygon) {
        if (style.paint == Paint::emissive && !polygon.emissive) return false;
        if (style.paint == Paint::flat && has_outline && !polygon.outline) return false;
        return style.paint == Paint::flat || !polygon.outline;
    };
    // Triangles are submitted with one fixed winding instead of toggling rlgl face culling:
    // that toggle is immediate while vertices are batched, so a batch flushed later was culled
    // with the state at flush time and creatures of the wrong handedness (mirrored, or just
    // unlucky earcut winding) disappeared. One begin/end pair per creature also keeps the
    // batch's draw-depth counter low.
    std::size_t total = 0;
    for (const auto& polygon : sprite.polygons) {
        if (drawn(polygon)) total += polygon.index_count;
    }
    if (total == 0) return;
    rlCheckRenderBatchLimit(static_cast<int>(total));
    rlBegin(RL_TRIANGLES);
    for (const auto& polygon : sprite.polygons) {
        if (!drawn(polygon)) continue;
        Color color = polygon.color;
        auto alpha = static_cast<unsigned char>(opacity * 255);
        if (style.paint == Paint::flat) {
            color = style.color;
        } else if (style.paint == Paint::natural) {
            if (!polygon.emissive) {
                if (style.recolor > 0) color = ColorLerp(color, style.color, style.recolor);
                if (style.shade > 0) color = ColorLerp(color, dark, .82F * style.shade);
            }
            color = ColorLerp(color, style.fade, 1 - opacity);
            alpha = 255;
        }
        rlColor4ub(color.r, color.g, color.b, static_cast<unsigned char>(color.a * alpha / 255));
        for (std::uint32_t i = 0; i < polygon.index_count; i += 3) {
            const auto* corner = &sprite.indices[polygon.first_index + i];
            const auto& a = placed[polygon.first_vertex + corner[0]];
            auto b = placed[polygon.first_vertex + corner[1]];
            auto c = placed[polygon.first_vertex + corner[2]];
            if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0) std::swap(b, c);
            rlVertex2f(a.x, a.y);
            rlVertex2f(b.x, b.y);
            rlVertex2f(c.x, c.y);
        }
    }
    rlEnd();
}

const CreatureArt& creature_art() {
    static const CreatureArt art = [] {
        CreatureArt loaded;
        if (!loaded.load(assets::abyss_creature_art())) {
            TraceLog(LOG_WARNING, "ART: creature artwork missing or invalid, using procedural shapes");
        }
        return loaded;
    }();
    return art;
}

}  // namespace abyss
