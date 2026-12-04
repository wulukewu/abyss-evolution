/**
 * @file portable_math.hpp
 * @brief Deterministic replacements for libm trigonometry so every backend and platform agree bitwise.
 */

#pragma once

namespace abyss::portable_math {

/**
 * @brief Pair of sine and cosine values returned together by sin_cos().
 */
struct SinCos {
    double sin; ///< Sine of the requested angle.
    double cos; ///< Cosine of the requested angle.
};

/**
 * @brief Compute both sine and cosine with fixed-order polynomial evaluation.
 *
 * Library sin/cos are avoided because rounding can differ per platform or
 * compiler flag, which would desynchronize the three execution backends that
 * must stay in lockstep. The Taylor series is evaluated in a fixed operation
 * order on reduced angles, giving identical results wherever IEEE-754 float
 * and double hold.
 *
 * @param radians Angle in `[-128, 128]`, the range every simulation angle stays within.
 * @return `{sin, cos}` pair, or quiet NaNs when the input lies outside the supported range.
 */
[[nodiscard]] SinCos sin_cos(double radians) noexcept;

/**
 * @brief Two-argument arctangent computed deterministically.
 *
 * Inputs must be finite; signed zeros on either axis select the expected
 * quadrant like the library version, but the reduction and the odd Taylor
 * expansion keep rounding identical across platforms.
 *
 * @param y Vertical component (finite).
 * @param x Horizontal component (finite).
 * @return Angle in (-pi, pi] measured from the positive x axis toward +y.
 */
[[nodiscard]] double atan2(double y, double x) noexcept;

}  // namespace abyss::portable_math
