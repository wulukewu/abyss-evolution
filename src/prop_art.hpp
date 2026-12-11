/**
 * @file prop_art.hpp
 * @brief Traced vector scenery (coral, kelp, vents, rock pillars, seabed, distant ridge).
 *
 * Produced offline by tools/art/trace_props.py from AI-generated source images
 * and embedded as assets/art/props.bin. Each prop is a list of flat-coloured
 * triangles in normalized space (x 0..1 across the width, y relative to the
 * vertical centre in widths). Drawing places the prop by its bottom-centre,
 * optionally mirrors it, sways its upper part (kelp) and fades or flattens its
 * colours for distance. Presentation only; gameplay areas are unaffected.
 *
 * Props are drawn as textured quads cut from the original generated images
 * (`assets/art/textures/<prop>.png`, the same normalized space as the vectors): a single quad, or a stack of
 * horizontal strips when the prop sways so the top bends. Tint and silhouette use the white mask texture.
 * The traced polygons remain the fallback and the look selected by set_textured_art(false).
 */

#pragma once

#include "art_texture.hpp"

#include <raylib.h>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace abyss {

/// Scenery pieces in the order written by tools/art/trace_props.py.
enum class Prop { coral_a, coral_b, kelp, vent, pillar_a, pillar_b, pillar_c, seabed, far_ridge, count };

/// Per-draw options for PropArt::draw().
struct PropStyle {
    Color tint = WHITE;        ///< Target colour for `tint_amount` (fog or water colour).
    float tint_amount = 0;     ///< How far traced colours move toward `tint` [0, 1].
    bool silhouette = false;   ///< Draw only the outer outline in `tint` (far, foggy layers).
    float alpha = 1;           ///< Opacity of the whole prop.
    float sway = 0;            ///< Horizontal sway at the top, in world units (kelp).
    float time = 0;            ///< Seconds driving the sway.
    bool mirror = false;       ///< Flip horizontally for variety.
};

/**
 * @brief Loaded scenery artwork; immutable after load.
 */
class PropArt {
public:
    /**
     * @brief Parse an embedded props.bin blob.
     * @param bytes Whole file contents.
     * @return True when valid; on failure the object stays empty.
     */
    bool load(std::span<const unsigned char> bytes);
    /** @brief Whether a prop has artwork. @param prop Prop to query. @return True if drawable. */
    [[nodiscard]] bool has(Prop prop) const;
    /** @brief Height divided by width. @param prop Prop to query. @return Aspect ratio (1 if missing). */
    [[nodiscard]] float aspect(Prop prop) const;
    /**
     * @brief Draw a prop standing on `base`.
     * @param prop  Which piece.
     * @param base  Bottom-centre position in the current coordinate space.
     * @param width Width in the same units.
     * @param style Colour, sway and mirroring options.
     */
    void draw(Prop prop, Vector2 base, float width, const PropStyle& style) const;

private:
    struct Polygon {
        Color color{};
        bool outline = false;
        std::uint32_t first_vertex = 0, vertex_count = 0, first_index = 0, index_count = 0;
    };
    struct Piece {
        bool present = false;
        float aspect = 1;
        std::vector<Polygon> polygons;
        std::vector<Vector2> vertices;
        std::vector<std::uint16_t> indices;
    };
    void ensure_textures() const;
    void draw_textured(const ArtTexture& texture, float aspect, Vector2 base, float width, const PropStyle& style) const;
    std::array<Piece, static_cast<std::size_t>(Prop::count)> pieces_{};
    mutable bool textures_tried_ = false;  ///< Texture upload runs lazily at the first draw (presentation cache only).
    mutable std::array<std::optional<ArtTexture>, static_cast<std::size_t>(Prop::count)> textures_{};
};

/**
 * @brief Shared scenery artwork loaded once from the embedded asset (empty when unavailable).
 * @return Process-wide immutable scenery artwork.
 */
[[nodiscard]] const PropArt& prop_art();

}  // namespace abyss
