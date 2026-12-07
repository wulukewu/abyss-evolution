/**
 * @file art_texture.hpp
 * @brief GPU textures of the artwork: RAII ownership, PNG decoding, white tint masks and the vector fallback switch.
 *
 * Creatures and scenery are drawn as textured meshes cut from the original generated images
 * (tools/art/texture.py writes one PNG per artwork under assets/art/textures, embedded into the executable). Every
 * artwork texture is accompanied by a "mask": the same alpha with every colour channel white, stored as a
 * second RGBA texture, which lets a tint or a fade be laid over the picture with ordinary alpha
 * blending and no custom shader. Presentation only; needs an OpenGL context (a raylib window).
 */

#pragma once

#include <raylib.h>

#include <cstdint>
#include <optional>
#include <utility>
#include <span>
#include <vector>

namespace abyss {

/**
 * @brief Move-only owner of a raylib texture.
 *
 * The destructor unloads the texture only while the window (and with it the GL context) still exists;
 * process-wide artwork objects are destroyed after CloseWindow(), when the driver has already freed it.
 */
class GpuTexture {
public:
    GpuTexture() = default;
    /** @brief Take ownership of an already uploaded texture. @param texture Texture to own (id 0 owns nothing). */
    explicit GpuTexture(Texture2D texture) noexcept : texture_(texture) {}
    GpuTexture(const GpuTexture&) = delete;
    GpuTexture& operator=(const GpuTexture&) = delete;
    /** @brief Transfer ownership. @param other Source, left empty. */
    GpuTexture(GpuTexture&& other) noexcept : texture_(std::exchange(other.texture_, Texture2D{})) {}
    /** @brief Transfer ownership, releasing the current texture. @param other Source, left empty. @return This object. */
    GpuTexture& operator=(GpuTexture&& other) noexcept {
        if (this != &other) {
            reset();
            texture_ = std::exchange(other.texture_, Texture2D{});
        }
        return *this;
    }
    ~GpuTexture() { reset(); }
    /** @brief OpenGL texture id (0 when empty). @return The id. */
    [[nodiscard]] unsigned int id() const noexcept { return texture_.id; }
    /** @brief Whether a texture is held. @return True when drawable. */
    [[nodiscard]] explicit operator bool() const noexcept { return texture_.id != 0; }

private:
    void reset() noexcept {
        if (texture_.id != 0 && IsWindowReady()) UnloadTexture(texture_);
        texture_ = Texture2D{};
    }
    Texture2D texture_{};
};

/// A decoded artwork texture together with its white tint mask.
struct ArtTexture {
    GpuTexture color;   ///< The picture (RGBA, mipmapped, trilinear, clamped).
    GpuTexture mask;    ///< Same silhouette, colour channels white (RGBA, mipmapped, trilinear, clamped).
    int width = 0;      ///< Texel columns.
    int height = 0;     ///< Texel rows.
};

/**
 * @brief Decode an embedded PNG and upload it with its mask.
 * @param png   Whole PNG file.
 * @param alpha Optional output: width x height alpha bytes of the picture (for building meshes).
 * @return The texture pair, or nothing when decoding or upload failed. Requires a window.
 */
[[nodiscard]] std::optional<ArtTexture> load_art_texture(std::span<const unsigned char> png,
                                                         std::vector<std::uint8_t>* alpha = nullptr);

/**
 * @brief Switch textured artwork on or off (off draws the traced flat-colour vector artwork, as before).
 * @param enabled False for the vector look (the `--vector-art` option, also used to compare the two looks).
 */
void set_textured_art(bool enabled) noexcept;
/** @brief Whether textured artwork is enabled (default true). @return The switch state. */
[[nodiscard]] bool textured_art() noexcept;

}  // namespace abyss
