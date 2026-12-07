/**
 * @file macos_dock_icon.hpp
 * @brief macOS-only Dock icon for the plain (unbundled) executable.
 *
 * A command-line executable has no application bundle, so macOS shows a generic icon in the Dock and
 * GLFW ignores window icons. Setting the application icon image at run time gives the Dock the game's
 * icon without changing how the game is built, packaged or started.
 */
#pragma once

#include <span>

namespace abyss {

/**
 * @brief Set the running application's Dock icon from encoded image bytes (macOS only).
 * @param image_bytes PNG data; nothing happens if it cannot be decoded.
 */
void set_macos_dock_icon(std::span<const unsigned char> image_bytes);

}  // namespace abyss
