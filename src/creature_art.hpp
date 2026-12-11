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
 * Natural-paint creatures are drawn as textured grid meshes: the original generated image
 * (`assets/art/textures/<species>.png`, same normalized sprite space as the vectors) is
 * mapped on a regular grid over the sprite whose vertices go through the same CreatureRig
 * deformation as the traced polygons, so swimming, fins, jaws and squash all apply. The traced vector
 * data still provides the flat paint (rim light, outlines), the emissive organ polygons and the fallback
 * when textures are unavailable or switched off (set_textured_art()).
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
#include "art_texture.hpp"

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
    /**
     * @brief Sprite width in body-size units: how long (nose to tail, antennae included) a creature of body size 1 is drawn.
     * @param species Species to query.
     * @return Width in body units (1 for unknown species).
     */
    [[nodiscard]] static float sprite_width(Species species);
    /**
     * @brief Where a normalized sprite coordinate sits on the body, in body-size units.
     * @param species Species to query.
     * @param sprite  Normalized sprite coordinate (x 0..1 tail to nose, y centred, in sprite widths).
     * @return Body coordinate (x forward, y down) for a creature of body size 1 facing right.
     */
    [[nodiscard]] static Vector2 body_point(Species species, Vector2 sprite);
    /**
     * @brief Number of triangles a draw submits (for budgets and benchmarks).
     * @param species  Species to query.
     * @param textured True for the textured grid mesh, false for the traced polygons of the full level.
     * @param lite     Textured: index of the grid (0 coarse, 1 medium, 2 fine); vector: 1 for the lite level.
     * @return Triangle count (0 when the species has no such data or textures are not loaded yet).
     */
    [[nodiscard]] std::size_t triangle_count(Species species, bool textured, std::size_t lite) const;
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
    /// Regular grid over the sprite bounds, reduced to the cells that contain any texture alpha.
    struct GridMesh {
        std::vector<Vector2> sprite;        ///< Vertex positions in normalized sprite space (rest pose).
        std::vector<Vector2> uv;            ///< Texture coordinates of the same vertices.
        std::vector<std::uint16_t> indices; ///< Two triangles per kept cell, shared vertices share indices.
        std::vector<std::int8_t> jaw_side;  ///< Per vertex: 0 no jaw, -1 upper jaw, +1 lower jaw (see CreatureRig::deform).
    };
    static constexpr std::size_t mesh_levels = 3;  ///< Coarse, medium and fine grid.
    struct Textured {
        ArtTexture texture;
        std::array<GridMesh, mesh_levels> meshes;  ///< Indexed from coarse (small on screen) to fine.
    };
    /// Grid with `columns` columns over a width x height alpha image. With a `mouth_line` (hinge x, y, tip x, y)
    /// a grid row is placed at the line's mean height, and every cell behind the hinge's reach is assigned to
    /// the upper or lower jaw by its centre; vertices shared by both sides are duplicated, so opening the jaw
    /// reveals the mouth interior instead of stretching the image.
    [[nodiscard]] static GridMesh build_grid(int columns, int width, int height, std::span<const std::uint8_t> alpha,
                                             std::optional<std::array<float, 4>> mouth_line);
    /// Load the textures of every species once a GL context exists (no-op afterwards or without one).
    void ensure_textures() const;
    static inline float pixels_per_unit_ = 0;
    std::array<Sprite, static_cast<std::size_t>(Species::count)> sprites_{};
    mutable bool textures_tried_ = false;  ///< Texture upload runs lazily at the first draw (presentation cache only).
    mutable std::array<Textured, static_cast<std::size_t>(Species::count)> textures_{};
    mutable std::array<bool, static_cast<std::size_t>(Species::count)> has_texture_{};
};

/**
 * @brief Shared artwork loaded once from the embedded asset (empty when unavailable).
 * @return Process-wide immutable artwork.
 */
[[nodiscard]] const CreatureArt& creature_art();

}  // namespace abyss
