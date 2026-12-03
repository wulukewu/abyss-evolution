#pragma once

namespace abyss::portable_math {

struct SinCos {
    double sin;
    double cos;
};

// Radians in [-128, 128], covering every simulation angle.
[[nodiscard]] SinCos sin_cos(double radians) noexcept;
// Finite coordinates, including signed zero on either axis.
[[nodiscard]] double atan2(double y, double x) noexcept;

}  // namespace abyss::portable_math
