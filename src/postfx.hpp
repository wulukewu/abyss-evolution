/**
 * @file postfx.hpp
 * @brief Offscreen color and glow layers composited with bloom and depth grading.
 *
 * The world is drawn twice per frame: once in ordinary colors and once into an
 * additive light layer holding only emissive things (the player school,
 * bioluminescence, food and danger). Only the light layer blooms. The composite
 * grades the color layer toward the current depth's palette, adds surface
 * caustics near the top of the ocean, adds the bloom and darkens the edges.
 * Interface drawing happens afterwards and is never graded. See
 * docs/ART_DIRECTION.md section 8.
 */

#pragma once

#include <raylib.h>

namespace abyss {

/**
 * @brief Inputs the composite needs about where the camera currently looks.
 */
struct GradeParams {
    Rectangle view{};  ///< World rectangle covered by the frame, so caustics stay attached to the world.
    float time = 0;    ///< Wall-clock seconds driving caustic motion.
    float depth = 0;   ///< Depth fraction of the school (0 at the surface, 1 at the floor).
    float brightness = 1;  ///< User exposure factor applied to the graded world (1 = shipped look).
};

/**
 * @brief Owns the GPU render targets and shaders of the layered world pass.
 *
 * Resources are created lazily for the current framebuffer size. When shaders
 * or render targets are unavailable prepare() returns false and the caller
 * draws the world directly, so the game stays playable without the effect.
 * The object must be destroyed while the window's GL context still exists.
 */
class PostFx {
public:
    /** @brief Defers all GPU allocation until prepare(). */
    PostFx() = default;
    /** @brief Releases shaders and render targets that were created. */
    ~PostFx();
    /** @brief Copying is disabled because the object owns GPU handles. */
    PostFx(const PostFx&) = delete;
    /** @brief Copy assignment is disabled alongside copy construction. */
    PostFx& operator=(const PostFx&) = delete;

    /**
     * @brief Ensure layers exist for a framebuffer size.
     * @param width  Framebuffer width in physical pixels.
     * @param height Framebuffer height in physical pixels.
     * @return True when layered drawing is available this frame.
     */
    [[nodiscard]] bool prepare(int width, int height);
    /** @brief Start drawing the ordinary color layer (cleared to the ocean ink). */
    void begin_color();
    /** @brief Finish the color layer. */
    void end_color();
    /** @brief Start drawing the light layer: cleared to black, additive blending. */
    void begin_glow();
    /** @brief Finish the light layer and blur it into the bloom targets. */
    void end_glow();
    /** @brief Width of the supersampled world layers in pixels. @return Layer width for the viewport. */
    [[nodiscard]] int layer_width() const { return layer_width_; }
    /** @brief Height of the supersampled world layers in pixels. @return Layer height for the viewport. */
    [[nodiscard]] int layer_height() const { return layer_height_; }
    /**
     * @brief Draw the graded, bloomed world onto the currently bound target.
     *
     * Expects a projection of one unit per physical pixel; the caller restores
     * its own projection afterwards for interface drawing.
     *
     * @param grade Camera view, time and school depth for the grade.
     */
    void composite(const GradeParams& grade);

private:
    void release();
    void blur(RenderTexture2D& from, RenderTexture2D& to, float dx, float dy);

    bool failed_ = false;
    int width_ = 0;          ///< Output framebuffer size.
    int height_ = 0;
    int layer_width_ = 0;    ///< World layers are supersampled (up to 2x) to smooth polygon edges.
    int layer_height_ = 0;
    Shader composite_{};
    Shader blur_{};
    int locations_[16]{};  ///< Cached composite/blur uniform locations, indexed by an enum in postfx.cpp.
    RenderTexture2D color_{};
    RenderTexture2D glow_{};
    RenderTexture2D bloom_[2]{};
    RenderTexture2D wide_[2]{};
};

}  // namespace abyss
