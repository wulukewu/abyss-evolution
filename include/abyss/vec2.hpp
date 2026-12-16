/**
 * @file vec2.hpp
 * @brief Minimal two-component vector type shared by every module of the project.
 */

#pragma once

#include <cmath>

namespace abyss {

/**
 * @brief Immutable-by-value vector storing a world position or direction.
 *
 * Coordinates are plain floats in world units; functions in this header never
 * mutate their arguments and always return fresh values.
 */
struct Vec2 {
    float x = 0.0F; ///< Horizontal component; grows toward the eastern ocean edge.
    float y = 0.0F; ///< Vertical component; grows downward with depth.
    /** @brief Exact member-wise equality. @return True when both components compare equal. */
    bool operator==(const Vec2&) const = default;
};

/**
 * @brief Component-wise sum of two vectors.
 * @param left  Left operand.
 * @param right Right operand.
 * @return A new vector holding the summed components.
 */
[[nodiscard]] constexpr Vec2 operator+(Vec2 left, Vec2 right) noexcept {
    return {left.x + right.x, left.y + right.y};
}

/**
 * @brief Component-wise difference of two vectors.
 * @param left  Minuend, typically the target or destination point.
 * @param right Subtrahend, typically the starting position.
 * @return A new vector pointing from `right` toward `left`.
 */
[[nodiscard]] constexpr Vec2 operator-(Vec2 left, Vec2 right) noexcept {
    return {left.x - right.x, left.y - right.y};
}

/**
 * @brief Scale a vector by a scalar magnitude such as speed or time.
 * @param vector Input vector.
 * @param scalar Multiplier; may be negative to reverse direction.
 * @return The scaled vector.
 */
[[nodiscard]] constexpr Vec2 operator*(Vec2 vector, float scalar) noexcept {
    return {vector.x * scalar, vector.y * scalar};
}

/**
 * @brief Squared Euclidean length computed in double precision.
 *
 * Using double keeps the squares of large world coordinates (the ocean is
 * 20000 x 16000 units) exact enough for every caller that compares distances,
 * and callers square-compare instead of calling sqrt() so no rounding creeps in.
 *
 * @param vector Input vector.
 * @return `x*x + y*y` accumulated in double, widened before each multiply.
 */
[[nodiscard]] constexpr double length_squared(Vec2 vector) noexcept {
    const double x = vector.x;
    const double y = vector.y;
    return x * x + y * y;
}

/**
 * @brief Check that both components are finite (no NaN or infinity).
 * @param vector Input vector.
 * @return True only when neither component is NaN or infinite.
 */
[[nodiscard]] inline bool is_finite(Vec2 vector) noexcept {
    return std::isfinite(vector.x) && std::isfinite(vector.y);
}

/**
 * @brief Return the unit-length copy of a vector.
 *
 * The length and quotient are computed in double; on any degenerate input
 * (zero length, non-finite length) this returns the zero vector rather than
 * NaN so callers can keep simulating without special-casing.
 *
 * @param vector Input vector of arbitrary magnitude.
 * @return Vector with length 1 pointing the same way, or `{0, 0}` for degenerate inputs.
 */
[[nodiscard]] inline Vec2 normalized(Vec2 vector) noexcept {
    const double length = std::sqrt(length_squared(vector));
    if (length == 0.0 || !std::isfinite(length)) {
        return {};
    }
    return {static_cast<float>(vector.x / length), static_cast<float>(vector.y / length)};
}

/**
 * @brief Clamp the magnitude of a vector to a maximum length.
 *
 * Used to bound steering forces and speeds; finite-but-too-long input is
 * rescaled via normalized(), while non-finite input degrades to `{0, 0}`.
 *
 * @param vector     Input vector.
 * @param max_length Largest permitted magnitude (world units).
 * @return A copy within the limit, or `{0, 0}` when the input is not finite.
 */
[[nodiscard]] inline Vec2 limited(Vec2 vector, float max_length) noexcept {
    if (!is_finite(vector)) {
        return {};
    }
    if (length_squared(vector) <= static_cast<double>(max_length) * max_length) {
        return vector;
    }
    return normalized(vector) * max_length;
}

}  // namespace abyss
