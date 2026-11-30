#pragma once

#include <cmath>

namespace abyss {

struct Vec2 {
    float x = 0.0F;
    float y = 0.0F;
    bool operator==(const Vec2&) const = default;
};

[[nodiscard]] constexpr Vec2 operator+(Vec2 left, Vec2 right) noexcept {
    return {left.x + right.x, left.y + right.y};
}

[[nodiscard]] constexpr Vec2 operator-(Vec2 left, Vec2 right) noexcept {
    return {left.x - right.x, left.y - right.y};
}

[[nodiscard]] constexpr Vec2 operator*(Vec2 vector, float scalar) noexcept {
    return {vector.x * scalar, vector.y * scalar};
}

[[nodiscard]] constexpr double length_squared(Vec2 vector) noexcept {
    const double x = vector.x;
    const double y = vector.y;
    return x * x + y * y;
}

[[nodiscard]] inline bool is_finite(Vec2 vector) noexcept {
    return std::isfinite(vector.x) && std::isfinite(vector.y);
}

[[nodiscard]] inline Vec2 normalized(Vec2 vector) noexcept {
    const double length = std::sqrt(length_squared(vector));
    if (length == 0.0 || !std::isfinite(length)) {
        return {};
    }
    return {static_cast<float>(vector.x / length), static_cast<float>(vector.y / length)};
}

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
