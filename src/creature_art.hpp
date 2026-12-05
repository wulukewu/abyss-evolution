/**
 * @file creature_art.hpp
 * @brief Traced vector creature artwork: binary loader and posed triangle drawing.
 *
 * Artwork is produced offline by tools/art/trace.py (AI-generated sprite ->
 * vtracer flat-colour shapes -> earcut triangles) and embedded as
 * assets/art/creatures.bin. At runtime each species is a list of flat-coloured
 * polygons in a normalized sprite space (x 0..1 from tail to nose, y centred,
 * same scale). Drawing maps that space onto the creature's pose, mirrors it
 * so the belly stays down, bends the tail with the swimming phase and can
 * darken, recolour, flatten or keep only emissive parts. Simulation geometry
 * is unaffected: art is presentation only.
 *
 * Each species carries two levels of detail: the full trace and a lite level (bold
 * silhouette, few flat tones, light organs and eye kept). CreatureArt::draw() picks
 * lite when the creature covers fewer than CreatureArt::lite_below_pixels physical
 * pixels, using the scale the renderer registers with set_pixels_per_unit().
 *
 * creatures.bin, version 2 (little endian):
 *   "ABSP", u32 version = 2, u32 species_count, then per species
 *   u32 species_index, f32 aspect (height / width), u8 has_eye, f32 eye_x, f32 eye_y,
 *   then two levels, full first and lite second. Each level is
 *     u32 polygons, u32 vertices, u32 indices,
 *     polygons x { u8 r, g, b, flags (1 emissive, 2 outline), u32 vertex_count, u32 index_count },
 *     vertices x { f32 x, f32 y } (normalized sprite space),
 *     indices x u16 (local to each polygon's vertices).
 * The eye position is shared by both levels. Loading is strict: any size or index
 * mismatch rejects the whole file.
 */

#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace abyss {

/// How a creature's polygons are coloured for one draw.
enum class Paint {
    natural,   ///< Traced colours (optionally recoloured toward a cue tint and darkened by shade).
    flat,      ///< Every polygon in one colour: rim copies, outlines and light-layer bodies.
    emissive,  ///< Only polygons traced as light organs (spots, glowing eyes, lures).
};

/// Per-draw styling for CreatureArt::draw().
struct ArtStyle {
    Paint paint = Paint::natural;  ///< Colouring mode.
    /// Natural mode stays opaque (stacked traced layers would show through each other);
    /// lower opacity instead fades colours toward this water colour.
    Color fade{8, 20, 30, 255};
    Color color = WHITE;           ///< Cue tint (natural) or the single colour (flat).
    float recolor = 0;             ///< Natural mode: how far colours move toward `color` [0, 1].
    float shade = 0;               ///< Natural mode: deep-water silhouette darkening [0, 1].
    float opacity = 1;             ///< Alpha multiplier.
    float scale = 1;               ///< Extra size multiplier on top of body size.
};

/**
 * @brief Loaded artwork for all species that have traced art.
 *
 * Immutable after load; safe to share by const reference.
 */
class CreatureArt {
public:
    /**
     * @brief Parse an embedded creatures.bin blob.
     * @param bytes Whole file contents.
     * @return True when the blob was valid; on failure the object stays empty.
     */
    bool load(std::span<const unsigned char> bytes);
    /** @brief Whether a species has traced artwork. @param species Species to query. @return True if drawable. */
    [[nodiscard]] bool has(Species species) const;
    /**
     * @brief Draw one creature with its current pose.
     * @param fish  Agent providing position, facing, size, speed and id-derived phase.
     * @param time  Session seconds driving the swimming bend.
     * @param style Colouring and size options.
     */
    void draw(const Agent& fish, float time, const ArtStyle& style) const;
    /**
     * @brief World position of the traced glowing eye, if the artwork has one.
     * @param fish Agent providing the pose.
     * @return Eye centre in world coordinates.
     */
    [[nodiscard]] std::optional<Vector2> eye(const Agent& fish) const;
    /**
     * @brief World position of the traced glowing lure bulb of an anglerfish after the stalk sways.
     * @param fish Agent providing the pose.
     * @param time Session seconds driving the sway (the same time passed to draw()).
     * @return Bulb centre in world coordinates, or nothing for other species or missing art.
     */
    [[nodiscard]] std::optional<Vector2> lure(const Agent& fish, float time) const;
    /**
     * @brief Register how many physical framebuffer pixels one world unit covers.
     *
     * The renderer sets this around world drawing; 0 (the default) means unknown and
     * always selects the full level, which is what menus want. Presentation state only.
     * @param pixels Physical pixels per world unit (camera zoom times framebuffer scale).
     */
    static void set_pixels_per_unit(float pixels);
    /// Creatures shorter than this many physical pixels use the lite level.
    static constexpr float lite_below_pixels = 80;

private:
    struct Polygon {
        Color color{};
        bool emissive = false;  ///< Light organ: drawn in Paint::emissive and never darkened.
        bool outline = false;   ///< Outer silhouette: the only shape drawn in Paint::flat.
        std::uint32_t first_vertex = 0, vertex_count = 0, first_index = 0, index_count = 0;
    };
    /// One level of detail: polygons plus their shared vertex and index lists.
    struct Level {
        std::vector<Polygon> polygons;
        std::vector<Vector2> vertices;    ///< Normalized coordinates.
        std::vector<std::uint16_t> indices;
    };
    enum LevelIndex : std::size_t { full = 0, lite = 1 };
    struct Sprite {
        bool present = false;
        float aspect = 1;                 ///< Height / width of the normalized sprite.
        std::optional<Vector2> eye;       ///< Normalized eye centre.
        std::array<Level, 2> levels;      ///< Indexed by LevelIndex.
    };
    static inline float pixels_per_unit_ = 0;
    std::array<Sprite, static_cast<std::size_t>(Species::count)> sprites_{};
};

/**
 * @brief Shared artwork loaded once from the embedded asset (empty when unavailable).
 * @return Process-wide immutable artwork.
 */
[[nodiscard]] const CreatureArt& creature_art();

}  // namespace abyss
