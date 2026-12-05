#include "prop_art.hpp"

#include "embedded_assets.hpp"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace abyss {
namespace {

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

void PropArt::draw(Prop prop, Vector2 base, float width, const PropStyle& style) const {
    const auto& piece = pieces_[static_cast<std::size_t>(prop)];
    if (!piece.present || style.alpha <= 0 || width <= 0) return;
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
