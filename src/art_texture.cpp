#include "art_texture.hpp"

#include <atomic>
#include <cstring>

namespace abyss {
namespace {

std::atomic<bool> textured_enabled{true};

GpuTexture finish(Texture2D texture) {
    if (texture.id == 0) return {};
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(texture, TEXTURE_WRAP_CLAMP);
    return GpuTexture(texture);
}

}  // namespace

void set_textured_art(bool enabled) noexcept { textured_enabled.store(enabled); }
bool textured_art() noexcept { return textured_enabled.load(); }

std::optional<ArtTexture> load_art_texture(std::span<const unsigned char> png, std::vector<std::uint8_t>* alpha) {
    Image image = LoadImageFromMemory(".png", png.data(), static_cast<int>(png.size()));
    if (image.data == nullptr || image.width <= 0 || image.height <= 0) return std::nullopt;
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    const auto texels = static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height);
    const auto* rgba = static_cast<const std::uint8_t*>(image.data);

    // White mask with the same alpha. Plain RGBA rather than a gray-alpha format: it behaves identically on every
    // driver (swizzled two-channel textures did not honour the alpha channel on the software GL used for checks).
    Image mask{MemAlloc(static_cast<unsigned>(texels * 4)), image.width, image.height, 1,
               PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    auto* pixels = static_cast<std::uint8_t*>(mask.data);
    if (alpha != nullptr) alpha->resize(texels);
    for (std::size_t t = 0; t < texels; ++t) {
        pixels[4 * t] = pixels[4 * t + 1] = pixels[4 * t + 2] = 255;
        pixels[4 * t + 3] = rgba[4 * t + 3];
        if (alpha != nullptr) (*alpha)[t] = rgba[4 * t + 3];
    }
    ArtTexture result;
    result.width = image.width;
    result.height = image.height;
    result.color = finish(LoadTextureFromImage(image));
    result.mask = finish(LoadTextureFromImage(mask));
    UnloadImage(image);
    UnloadImage(mask);
    if (!result.color || !result.mask) return std::nullopt;
    return result;
}

}  // namespace abyss
