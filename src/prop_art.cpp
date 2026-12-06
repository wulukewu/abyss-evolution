#include "prop_art.hpp"

#include "art_texture.hpp"
#include "embedded_assets.hpp"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace abyss {
namespace {

using Bytes = std::span<const unsigned char>;
// Embedded texture of each prop, in Prop order (assets/art/textures/<prop>.png).
constexpr std::array<Bytes (*)(), static_cast<std::size_t>(Prop::count)> texture_bytes{
    &assets::abyss_tex_coral_a, &assets::abyss_tex_coral_b, &assets::abyss_tex_kelp, &assets::abyss_tex_vent,
    &assets::abyss_tex_pillar_a, &assets::abyss_tex_pillar_b, &assets::abyss_tex_pillar_c, &assets::abyss_tex_seabed,
    &assets::abyss_tex_far_ridge};
constexpr int sway_strips = 16;  // horizontal strips of a swaying prop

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

}  // namespace

bool PropArt::load(std::span<const unsigned char> bytes) {
    Reader in(bytes);
    char magic[4]{};
    std::uint32_t version = 0, count = 0;
    if (!in.read(magic) || std::memcmp(magic, "ABPR", 4) != 0 || !in.read(version) || version != 1 || !in.read(count)) {
        return false;
    }
    decltype(pieces_) loaded{};
    for (std::uint32_t p = 0; p < count; ++p) {
        std::uint32_t index = 0, polygons = 0, vertices = 0, indices = 0;
        float aspect = 1;
        if (!in.read(index) || index >= loaded.size() || !in.read(aspect) || !in.read(polygons) ||
            !in.read(vertices) || !in.read(indices)) {
            return false;
        }
        auto& piece = loaded[index];
        piece.present = true;
        piece.aspect = aspect;
        piece.polygons.resize(polygons);
        std::uint32_t first_vertex = 0, first_index = 0;
        for (auto& polygon : piece.polygons) {
            std::uint8_t rgbf[4]{};
            std::uint32_t vertex_count = 0, index_count = 0;
            if (!in.read(rgbf) || !in.read(vertex_count) || !in.read(index_count) || index_count % 3 != 0) return false;
            polygon = {{rgbf[0], rgbf[1], rgbf[2], 255}, (rgbf[3] & 2) != 0, first_vertex, vertex_count, first_index,
                       index_count};
            first_vertex += vertex_count;
            first_index += index_count;
        }
        if (first_vertex != vertices || first_index != indices) return false;
        std::vector<float> coordinates;
        if (!in.read(coordinates, std::size_t{vertices} * 2) || !in.read(piece.indices, indices)) return false;
        piece.vertices.resize(vertices);
        for (std::uint32_t v = 0; v < vertices; ++v) piece.vertices[v] = {coordinates[2 * v], coordinates[2 * v + 1]};
        for (const auto& polygon : piece.polygons) {
            for (std::uint32_t i = 0; i < polygon.index_count; ++i) {
                if (piece.indices[polygon.first_index + i] >= polygon.vertex_count) return false;
            }
        }
    }
    pieces_ = std::move(loaded);
    return true;
}

bool PropArt::has(Prop prop) const { return pieces_[static_cast<std::size_t>(prop)].present; }

float PropArt::aspect(Prop prop) const {
    const auto& piece = pieces_[static_cast<std::size_t>(prop)];
    return piece.present ? piece.aspect : 1.0F;
}

void PropArt::ensure_textures() const {
    if (textures_tried_ || !IsWindowReady()) return;
    textures_tried_ = true;
    for (std::size_t p = 0; p < pieces_.size(); ++p) {
        if (!pieces_[p].present) continue;
        textures_[p] = load_art_texture(texture_bytes[p]());
        if (!textures_[p]) TraceLog(LOG_WARNING, "ART: prop texture %d could not be loaded, using the traced vector art", static_cast<int>(p));
    }
}

void PropArt::draw(Prop prop, Vector2 base, float width, const PropStyle& style) const {
    const auto& piece = pieces_[static_cast<std::size_t>(prop)];
    if (!piece.present || style.alpha <= 0 || width <= 0) return;
    if (textured_art()) {
        ensure_textures();
        if (const auto& texture = textures_[static_cast<std::size_t>(prop)]) {
            draw_textured(*texture, piece.aspect, base, width, style);
            return;
        }
    }
    thread_local std::vector<Vector2> placed;
    placed.resize(piece.vertices.size());
    const float half_height = piece.aspect * .5F;
    for (std::size_t v = 0; v < piece.vertices.size(); ++v) {
        const auto local = piece.vertices[v];
        // Height above the base as a fraction of the prop height (0 at the base, 1 at the top).
        const float up = std::clamp((half_height - local.y) / piece.aspect, 0.0F, 1.0F);
        float x = (local.x - .5F) * width * (style.mirror ? -1.0F : 1.0F);
        if (style.sway != 0) x += style.sway * up * up * std::sin(style.time * .7F + up * 3.1F + base.x * .013F);
        placed[v] = {base.x + x, base.y + (local.y - half_height) * width};
    }
    std::size_t total = 0;
    for (const auto& polygon : piece.polygons) {
        if (polygon.outline == style.silhouette) total += polygon.index_count;
    }
    if (total == 0) return;
    const auto alpha = static_cast<unsigned char>(std::clamp(style.alpha, 0.0F, 1.0F) * 255);
    rlCheckRenderBatchLimit(static_cast<int>(total));
    rlBegin(RL_TRIANGLES);
    for (const auto& polygon : piece.polygons) {
        if (polygon.outline != style.silhouette) continue;
        const Color color = style.silhouette ? style.tint : ColorLerp(polygon.color, style.tint, style.tint_amount);
        rlColor4ub(color.r, color.g, color.b, alpha);
        for (std::uint32_t i = 0; i < polygon.index_count; i += 3) {
            const auto* corner = &piece.indices[polygon.first_index + i];
            const auto a = placed[polygon.first_vertex + corner[0]];
            auto b = placed[polygon.first_vertex + corner[1]];
            auto c = placed[polygon.first_vertex + corner[2]];
            // One fixed winding, so face culling never drops mirrored triangles.
            if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0) std::swap(b, c);
            rlVertex2f(a.x, a.y);
            rlVertex2f(b.x, b.y);
            rlVertex2f(c.x, c.y);
        }
    }
    rlEnd();
}

void PropArt::draw_textured(const ArtTexture& texture, float aspect, Vector2 base, float width, const PropStyle& style) const {
    // Strips from the top (v = 0) to the base (v = 1); a still prop is one quad.
    const int strips = style.sway != 0 ? sway_strips : 1;
    const float half_height = aspect * .5F;
    const auto place = [&](float u, float v) {
        const float local_y = (v - .5F) * aspect;
        const float up = std::clamp((half_height - local_y) / aspect, 0.0F, 1.0F);
        float x = (u - .5F) * width * (style.mirror ? -1.0F : 1.0F);
        if (style.sway != 0) x += style.sway * up * up * std::sin(style.time * .7F + up * 3.1F + base.x * .013F);
        return Vector2{base.x + x, base.y + (local_y - half_height) * width};
    };
    const float alpha = std::clamp(style.alpha, 0.0F, 1.0F);
    // Strips go out as quads: raylib's native primitive. Indexed triangle lists in RL_TRIANGLES mode lose vertices
    // when the texture changes between draw calls (batch alignment), quads do not.
    const auto submit = [&](unsigned int id, Color color) {
        rlCheckRenderBatchLimit(4 * strips);
        // rlBegin first: starting a draw of another mode resets that draw call to the default texture.
        rlBegin(RL_QUADS);
        rlSetTexture(id);
        rlColor4ub(color.r, color.g, color.b, color.a);
        for (int s = 0; s < strips; ++s) {
            const float v0 = static_cast<float>(s) / static_cast<float>(strips);
            const float v1 = static_cast<float>(s + 1) / static_cast<float>(strips);
            Vector2 corner[4] = {place(0, v0), place(1, v0), place(1, v1), place(0, v1)};
            Vector2 uv[4] = {{0, v0}, {1, v0}, {1, v1}, {0, v1}};
            // One fixed winding (the one DrawTexturePro emits), so face culling never drops mirrored strips.
            const auto cross = (corner[1].x - corner[0].x) * (corner[3].y - corner[0].y) -
                               (corner[1].y - corner[0].y) * (corner[3].x - corner[0].x);
            if (cross > 0) {
                std::swap(corner[1], corner[3]);
                std::swap(uv[1], uv[3]);
            }
            for (int k = 0; k < 4; ++k) {
                rlTexCoord2f(uv[k].x, uv[k].y);
                rlVertex2f(corner[k].x, corner[k].y);
            }
        }
        rlEnd();
        // Back to the default (white) texture; rlSetTexture(0) would leave this one bound for the next draw.
        rlSetTexture(rlGetTextureIdDefault());
    };
    const auto byte = [](float value) { return static_cast<unsigned char>(std::clamp(value, 0.0F, 1.0F) * 255 + .5F); };
    if (style.silhouette) {
        // Far layers: the outline of the picture in one colour.
        submit(texture.mask.id(), {style.tint.r, style.tint.g, style.tint.b, byte(alpha)});
        return;
    }
    const float tint = std::clamp(style.tint_amount, 0.0F, 1.0F);
    if (tint < .995F) submit(texture.color.id(), {255, 255, 255, byte(alpha)});
    if (tint > 0) submit(texture.mask.id(), {style.tint.r, style.tint.g, style.tint.b, byte(tint * alpha)});
}

const PropArt& prop_art() {
    static const PropArt art = [] {
        PropArt loaded;
        if (!loaded.load(assets::abyss_prop_art())) {
            TraceLog(LOG_WARNING, "ART: scenery artwork missing or invalid, using procedural shapes");
        }
        return loaded;
    }();
    return art;
}

}  // namespace abyss
