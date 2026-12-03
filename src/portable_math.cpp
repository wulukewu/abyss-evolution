#include "abyss/portable_math.hpp"

#include <array>
#include <cmath>
#include <limits>

namespace abyss::portable_math {
namespace {

static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<float>::digits == 24 &&
              std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53);

constexpr double half_pi = 0x1.921fb54442d18p+0;
constexpr double quarter_pi = half_pi / 2;
constexpr double two_over_pi = 0x1.45f306dc9c883p-1;
// Split pi/2 so the leading product and subtraction are exact for our quadrants.
constexpr double half_pi_high = 0x1.921fb54400000p+0;
constexpr double half_pi_low = 0x1.0b4611a626331p-34;

template<std::size_t N>
double evaluate(double x, const std::array<double, N>& coefficients) noexcept {
    double value = coefficients.back();
    for (std::size_t i = N - 1; i != 0; --i) value = value * x + coefficients[i - 1];
    return value;
}

double reduced_atan(double value) noexcept {
    // Odd Taylor polynomial through x^41, after reduction to |x| <= sqrt(2)-1.
    constexpr auto coefficients = [] {
        std::array<double, 21> terms{};
        for (std::size_t i = 0; i < terms.size(); ++i) {
            terms[i] = (i % 2 == 0 ? 1.0 : -1.0) / (2 * i + 1);
        }
        return terms;
    }();
    return value * evaluate(value * value, coefficients);
}

}  // namespace

SinCos sin_cos(double radians) noexcept {
    if (!(radians >= -128 && radians <= 128)) {
        constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
        return {nan, nan};
    }
    if (radians == 0) return {radians, 1};
    const int quadrant = static_cast<int>(radians * two_over_pi + (radians < 0 ? -0.5 : 0.5));
    const double x = (radians - quadrant * half_pi_high) - quadrant * half_pi_low;
    const double z = x * x;
    // Taylor polynomials on [-pi/4, pi/4], evaluated in a fixed order.
    constexpr std::array sine_terms{-1.0 / 6, 1.0 / 120, -1.0 / 5040, 1.0 / 362880,
        -1.0 / 39916800, 1.0 / 6227020800, -1.0 / 1307674368000, 1.0 / 355687428096000};
    constexpr std::array cosine_terms{-1.0 / 2, 1.0 / 24, -1.0 / 720, 1.0 / 40320,
        -1.0 / 3628800, 1.0 / 479001600, -1.0 / 87178291200, 1.0 / 20922789888000};
    const double sin = x + x * z * evaluate(z, sine_terms);
    const double cos = 1 + z * evaluate(z, cosine_terms);
    switch (static_cast<unsigned>(quadrant) & 3u) {
    case 0: return {sin, cos};
    case 1: return {cos, -sin};
    case 2: return {-sin, -cos};
    default: return {-cos, sin};
    }
}

double atan2(double y, double x) noexcept {
    const double horizontal = std::abs(x);
    const double vertical = std::abs(y);
    const bool steep = vertical > horizontal;
    const double larger = steep ? vertical : horizontal;
    const double ratio = larger == 0 ? 0 : (steep ? horizontal : vertical) / larger;
    // Shift angles above pi/8 down by pi/4 so the series stays accurate near the diagonal.
    double angle = ratio > 0x1.a827999fcef32p-2
        ? quarter_pi + reduced_atan((ratio - 1) / (ratio + 1))
        : reduced_atan(ratio);
    if (steep) angle = half_pi - angle;
    if (std::signbit(x)) angle = 2 * half_pi - angle;
    return std::signbit(y) ? -angle : angle;
}

}  // namespace abyss::portable_math
