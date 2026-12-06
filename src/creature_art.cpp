#include "creature_art.hpp"

#include "art_texture.hpp"
#include "creature_rig.hpp"
#include "embedded_assets.hpp"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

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

using Bytes = std::span<const unsigned char>;
// Embedded texture of each species, in Species order (assets/art/textures/<species>.png).
constexpr std::array<Bytes (*)(), static_cast<std::size_t>(Species::count)> texture_bytes{
    &assets::abyss_tex_player, &assets::abyss_tex_shoal, &assets::abyss_tex_shrimp, &assets::abyss_tex_puffer,
    &assets::abyss_tex_shallow_hunter, &assets::abyss_tex_lanternfish, &assets::abyss_tex_jellyfish,
    &assets::abyss_tex_squid, &assets::abyss_tex_barracuda, &assets::abyss_tex_angler, &assets::abyss_tex_gulper,
    &assets::abyss_tex_octopus, &assets::abyss_tex_leviathan};

// Grid columns of the coarse / medium / fine mesh. Rows follow the aspect ratio so cells stay near square.
constexpr std::array<int, 3> grid_columns{14, 28, 48};
// A creature shorter than these many physical pixels uses the coarse / medium mesh.
constexpr float coarse_below_pixels = 110, medium_below_pixels = 320;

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

CreatureArt::GridMesh CreatureArt::build_grid(int columns, int width, int height, std::span<const std::uint8_t> alpha,
                                              std::optional<std::array<float, 4>> mouth_line) {
    const std::optional<float> split_y =
        mouth_line ? std::optional<float>(((*mouth_line)[1] + (*mouth_line)[3]) * .5F) : std::nullopt;
    const float aspect = static_cast<float>(height) / static_cast<float>(width);
    const float cell = 1.0F / static_cast<float>(columns);
    // Row boundaries as texture v in [0, 1]: uniform, or uniform on each side of the split row.
    std::vector<float> row_v;
    const float split_v = split_y ? *split_y / aspect + .5F : -1.0F;
    if (split_y && split_v > 2 * cell / aspect && split_v < 1 - 2 * cell / aspect) {
        const int above = std::max(1, static_cast<int>(std::lround(split_v * aspect / cell)));
        const int below = std::max(1, static_cast<int>(std::lround((1 - split_v) * aspect / cell)));
        for (int j = 0; j <= above; ++j) row_v.push_back(split_v * static_cast<float>(j) / static_cast<float>(above));
        for (int j = 1; j <= below; ++j) row_v.push_back(split_v + (1 - split_v) * static_cast<float>(j) / static_cast<float>(below));
    } else {
        const int rows = std::max(1, static_cast<int>(std::ceil(aspect * static_cast<float>(columns))));
        for (int j = 0; j <= rows; ++j) row_v.push_back(static_cast<float>(j) / static_cast<float>(rows));
    }
    const int rows = static_cast<int>(row_v.size()) - 1;
    const int stride = columns + 1;
    // A cell is kept when any texel under it (one texel of margin for filtering) is not fully transparent.
    std::vector<std::uint8_t> kept(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows), 0);
    for (int j = 0; j < rows; ++j) {
        const int y0 = std::max(0, static_cast<int>(std::floor(row_v[static_cast<std::size_t>(j)] * static_cast<float>(height))) - 1);
        const int y1 = std::min(height, static_cast<int>(std::ceil(row_v[static_cast<std::size_t>(j) + 1] * static_cast<float>(height))) + 1);
        for (int i = 0; i < columns; ++i) {
            const int x0 = std::max(0, i * width / columns - 1), x1 = std::min(width, (i + 1) * width / columns + 1);
            bool any = false;
            for (int y = y0; y < y1 && !any; ++y) {
                for (int x = x0; x < x1; ++x) {
                    if (alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] > 3) {
                        any = true;
                        break;
                    }
                }
            }
            kept[static_cast<std::size_t>(j) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(i)] = any;
        }
    }
    GridMesh mesh;
    // One vertex slot per grid corner and jaw side (0 none, 1 upper, 2 lower).
    std::vector<std::int32_t> remap(static_cast<std::size_t>(stride) * static_cast<std::size_t>(rows + 1) * 3, -1);
    const auto vertex = [&](int i, int j, int side) {
        auto& slot = remap[(static_cast<std::size_t>(j) * static_cast<std::size_t>(stride) + static_cast<std::size_t>(i)) * 3 +
                           static_cast<std::size_t>(side < 0 ? 1 : side > 0 ? 2 : 0)];
        if (slot < 0) {
            slot = static_cast<std::int32_t>(mesh.sprite.size());
            const float u = static_cast<float>(i) / static_cast<float>(columns);
            const float v = row_v[static_cast<std::size_t>(j)];
            mesh.uv.push_back({u, v});
            mesh.sprite.push_back({u, (v - .5F) * aspect});  // sprite y is centred and measured in widths
            mesh.jaw_side.push_back(static_cast<std::int8_t>(side));
        }
        return static_cast<std::uint16_t>(slot);
    };
    // Which jaw a cell belongs to: by the side of the mouth line its centre lies on, for cells ahead of
    // the hinge; cells behind it (and every cell of jawless species) take no side.
    const auto cell_side = [&](int i, int j) {
        if (!mouth_line) return 0;
        const auto [hx, hy, mx, my] = *mouth_line;
        const float cx = (static_cast<float>(i) + .5F) / static_cast<float>(columns);
        const float cy = ((row_v[static_cast<std::size_t>(j)] + row_v[static_cast<std::size_t>(j) + 1]) * .5F - .5F) * aspect;
        const float dx = mx - hx, dy = my - hy, length = std::hypot(dx, dy);
        const float along = ((cx - hx) * dx + (cy - hy) * dy) / length;
        if (along < -.03F) return 0;
        return (dx * (cy - hy) - dy * (cx - hx)) / length > 0 ? 1 : -1;
    };
    for (int j = 0; j < rows; ++j) {
        for (int i = 0; i < columns; ++i) {
            if (!kept[static_cast<std::size_t>(j) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(i)]) continue;
            const int side = cell_side(i, j);
            const auto a = vertex(i, j, side), b = vertex(i + 1, j, side), c = vertex(i, j + 1, side),
                       d = vertex(i + 1, j + 1, side);
            // Alternate the diagonal so the triangulation has no preferred direction.
            if (((i + j) & 1) == 0) {
                mesh.indices.insert(mesh.indices.end(), {a, b, d, a, d, c});
            } else {
                mesh.indices.insert(mesh.indices.end(), {a, b, c, b, d, c});
            }
        }
    }
    return mesh;
}

float CreatureArt::sprite_width(Species species) {
    const auto index = static_cast<std::size_t>(species);
    return index < fits.size() ? fits[index].right - fits[index].left : 1.0F;
}

std::size_t CreatureArt::triangle_count(Species species, bool textured, std::size_t lite) const {
    const auto index = static_cast<std::size_t>(species);
    if (index >= sprites_.size() || !sprites_[index].present) return 0;
    if (textured) {
        ensure_textures();
        return lite < mesh_levels && has_texture_[index] ? textures_[index].meshes[lite].indices.size() / 3 : 0;
    }
    std::size_t count = 0;
    for (const auto& polygon : sprites_[index].levels[lite != 0 ? CreatureArt::lite : CreatureArt::full].polygons) {
        if (!polygon.outline) count += polygon.index_count / 3;
    }
    return count;
}

Vector2 CreatureArt::body_point(Species species, Vector2 sprite) {
    const auto index = static_cast<std::size_t>(species);
    if (index >= fits.size()) return sprite;
    const auto& fit = fits[index];
    const float width = fit.right - fit.left;
    return {fit.left + sprite.x * width, (sprite.y - fit.center_y) * width};
}

void CreatureArt::ensure_textures() const {
    if (textures_tried_ || !IsWindowReady()) return;
    textures_tried_ = true;
    for (std::size_t s = 0; s < sprites_.size(); ++s) {
        if (!sprites_[s].present) continue;
        std::vector<std::uint8_t> alpha;
        auto loaded = load_art_texture(texture_bytes[s](), &alpha);
        if (!loaded) {
            TraceLog(LOG_WARNING, "ART: texture %d could not be loaded, using the traced vector art", static_cast<int>(s));
            continue;
        }
        auto& slot = textures_[s];
        // The mouth line gets its own grid row, and the cells split into upper and lower jaw along it.
        const auto line = CreatureRig::regions(static_cast<Species>(s)).mouth_line;
        for (std::size_t level = 0; level < mesh_levels; ++level) {
            slot.meshes[level] = build_grid(grid_columns[level], loaded->width, loaded->height, alpha, line);
        }
        slot.texture = std::move(*loaded);
        has_texture_[s] = true;
    }
}

void CreatureArt::draw(const Agent& fish, float time, const ArtStyle& style) const {
    const auto& entry = sprites_[static_cast<std::size_t>(fish.species)];
    if (!entry.present || style.opacity <= 0) return;
    const auto pose = pose_of(fish, style.scale);
    // Level of detail: physical pixels covered by the body length (unknown scale = full).
    const float body_pixels = pixels_per_unit_ > 0 ? pose.size * pose.width * pixels_per_unit_ : 0;
    const bool small = pixels_per_unit_ > 0 && body_pixels < lite_below_pixels;
    const Level& sprite = entry.levels[small ? lite : full];
    const CreatureRig rig(fish, time, pose.fit.upright, pose.width);

    const Textured* textured = nullptr;
    if (style.paint == Paint::natural && textured_art()) {
        ensure_textures();
        if (has_texture_[static_cast<std::size_t>(fish.species)]) textured = &textures_[static_cast<std::size_t>(fish.species)];
    }
    // Traced emissive organs are laid over the picture when the body is darkened or recoloured, so eyes and
    // lights keep their colour in deep water as before.
    const bool organ_overlay = textured != nullptr && (style.shade > .05F || style.recolor > 0);
    const bool vector_pass = textured == nullptr || organ_overlay;

    // Transform every traced vertex once; polygons then index into this scratch list.
    thread_local std::vector<Vector2> placed;
    if (vector_pass) {
        placed.resize(sprite.vertices.size());
        for (std::size_t v = 0; v < sprite.vertices.size(); ++v) {
            const auto posed = rig.deform(sprite.vertices[v]);
            placed[v] = pose.place_sprite(posed);
        }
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

    if (textured != nullptr) {
        const auto& mesh = textured->meshes[body_pixels > 0 && body_pixels < coarse_below_pixels ? 0
                                            : body_pixels > 0 && body_pixels < medium_below_pixels ? 1 : 2];
        thread_local std::vector<Vector2> grid;
        grid.resize(mesh.sprite.size());
        for (std::size_t v = 0; v < mesh.sprite.size(); ++v) {
            grid[v] = pose.place_sprite(rig.deform(mesh.sprite[v], mesh.jaw_side[v]));
        }
        // One textured submission with the given vertex colour. Triangles keep a single winding (see the
        // vector path below), so face culling never drops mirrored creatures.
        // Cells go out as quads (raylib's native primitive, indexed as two triangles) with a single winding.
        const auto submit = [&](unsigned int texture, Color color) {
            const std::size_t cells = mesh.indices.size() / 6;
            rlCheckRenderBatchLimit(static_cast<int>(cells * 8));  // worst case: every cell folded, two degenerate quads each
            // rlBegin first: starting a draw of another mode resets that draw call to the default texture.
            rlBegin(RL_QUADS);
            rlSetTexture(texture);
            rlColor4ub(color.r, color.g, color.b, color.a);
            for (std::size_t cell = 0; cell < cells; ++cell) {
                // Corners in order top-left, top-right, bottom-right, bottom-left taken from the cell's triangles.
                const std::uint16_t* t = &mesh.indices[cell * 6];
                std::size_t corner[4];
                if (t[3] == t[0]) {  // (a,b,d),(a,d,c)
                    corner[0] = t[0]; corner[1] = t[1]; corner[2] = t[2]; corner[3] = t[5];
                } else {             // (a,b,c),(b,d,c)
                    corner[0] = t[0]; corner[1] = t[1]; corner[2] = t[4]; corner[3] = t[2];
                }
                const auto& a = grid[corner[0]];
                const auto& b = grid[corner[1]];
                const auto& c = grid[corner[2]];
                const auto& d = grid[corner[3]];
                // Signed area (shoelace): raylib emits textured quads with a negative signed area on screen; give every quad that winding.
                const float area = (a.x * b.y - b.x * a.y) + (b.x * c.y - c.x * b.y) + (c.x * d.y - d.x * c.y) + (d.x * a.y - a.x * d.y);
                if (area > 0) std::swap(corner[1], corner[3]);
                const auto emit = [&](std::size_t k) {
                    rlTexCoord2f(mesh.uv[k].x, mesh.uv[k].y);
                    rlVertex2f(grid[k].x, grid[k].y);
                };
                // raylib splits a quad along its 0-2 diagonal into (0,1,2) and (0,2,3), and face culling drops any
                // triangle wound the other way. A cell the rig bends into a non-convex shape (fin flaps, tail wave)
                // has a reflex corner: split along the diagonal through it so both halves keep the winding, instead
                // of losing one half (the dark specks seen on school fish). With the negative area convention a
                // corner turning the other way (positive cross product) is the reflex one.
                int reflex = -1, reflex_count = 0;
                for (int i = 0; i < 4; ++i) {
                    const auto& p = grid[corner[static_cast<std::size_t>(i)]];
                    const auto& q = grid[corner[static_cast<std::size_t>((i + 1) % 4)]];
                    const auto& r = grid[corner[static_cast<std::size_t>((i + 2) % 4)]];
                    if ((q.x - p.x) * (r.y - q.y) - (q.y - p.y) * (r.x - q.x) > 1e-4F) {
                        reflex = (i + 1) % 4;
                        ++reflex_count;
                    }
                }
                if (reflex_count <= 1) {
                    if (reflex > 0) std::rotate(corner, corner + reflex, corner + 4);
                    for (const std::size_t k : corner) emit(k);
                } else {
                    // Folded over itself (bow tie): two triangles, each wound on its own, as degenerate quads.
                    for (const auto& tri : {std::array<int, 3>{0, 1, 2}, std::array<int, 3>{0, 2, 3}}) {
                        auto first = corner[tri[0]], second = corner[tri[1]], third = corner[tri[2]];
                        const auto& p = grid[first];
                        const auto& q = grid[second];
                        const auto& r = grid[third];
                        if ((q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x) > 0) std::swap(second, third);
                        emit(first);
                        emit(second);
                        emit(third);
                        emit(third);
                    }
                }
            }
            rlEnd();
            // Back to the default (white) texture: rlSetTexture(0) leaves the current draw call on this texture and
            // the untextured triangles drawn next would inherit it.
            rlSetTexture(rlGetTextureIdDefault());
        };
        // Colour of the body = lerp(lerp(texel, tint, recolor), dark, d) faded toward the water colour.
        // Pass 1 is the picture; when anything must be mixed in, pass 2 lays the white mask over it in the
        // single colour C with alpha A so that texel * (1 - A) + C * A equals the full mix exactly.
        const float d = .82F * std::clamp(style.shade, 0.0F, 1.0F);
        const float r = std::clamp(style.recolor, 0.0F, 1.0F);
        const float f = 1 - opacity;
        if (r > 0 || f > .004F) {
            submit(textured->texture.color.id(), WHITE);
            const float keep = (1 - d) * (1 - r) * (1 - f);
            const float cover = 1 - keep;
            const auto mix = [&](unsigned char t, unsigned char k, unsigned char w) {
                const float sum = t * r * (1 - d) * (1 - f) + k * d * (1 - f) + w * f;
                return static_cast<unsigned char>(std::clamp(sum / cover, 0.0F, 255.0F));
            };
            submit(textured->texture.mask.id(), {mix(style.color.r, dark.r, style.fade.r), mix(style.color.g, dark.g, style.fade.g),
                                                 mix(style.color.b, dark.b, style.fade.b), static_cast<unsigned char>(cover * 255)});
        } else {
            const auto grey = static_cast<unsigned char>(255 * (1 - d));
            submit(textured->texture.color.id(), {grey, grey, grey, 255});
        }
        if (!organ_overlay) return;
    }

    const bool has_outline = std::ranges::any_of(sprite.polygons, &Polygon::outline);
    // Which polygons this paint mode draws.
    const auto drawn = [&](const Polygon& polygon) {
        if (organ_overlay) return polygon.emissive && !polygon.outline;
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
