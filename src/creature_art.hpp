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

private:
    struct Polygon {
        Color color{};
        bool emissive = false;  ///< Light organ: drawn in Paint::emissive and never darkened.
        bool outline = false;   ///< Outer silhouette: the only shape drawn in Paint::flat.
        std::uint32_t first_vertex = 0, vertex_count = 0, first_index = 0, index_count = 0;
    };
    struct Sprite {
        bool present = false;
        float aspect = 1;                 ///< Height / width of the normalized sprite.
        std::optional<Vector2> eye;       ///< Normalized eye centre.
        std::vector<Polygon> polygons;
        std::vector<Vector2> vertices;    ///< Normalized coordinates.
        std::vector<std::uint16_t> indices;
    };
    std::array<Sprite, static_cast<std::size_t>(Species::count)> sprites_{};
};

/**
 * @brief Shared artwork loaded once from the embedded asset (empty when unavailable).
 * @return Process-wide immutable artwork.
 */
[[nodiscard]] const CreatureArt& creature_art();

}  // namespace abyss
