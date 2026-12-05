#include "abyss/basin.hpp"

#include "abyss/simulation.hpp"

#include <algorithm>
#include <array>
#include <span>

namespace abyss {
namespace {

struct Knot {
    float key;   ///< Depth fraction (walls) or x fraction (floor).
    float value; ///< Matching x fraction (walls) or depth fraction (floor).
};

// Side walls as x fractions per depth fraction and the abyss floor as depth fractions per x
// fraction, generated once by tools/basin/gen_basin.py (fixed seed, then pasted as constants so
// the simulation never evaluates noise): the sunlit surface spans the whole width, the walls close
// in through the twilight zone into a canyon mouth at 74% depth, and the canyon winds left, right
// and back down to the Leviathan's arena (lair at 95.5% depth); layered offsets give rugged
// outcrops and bays.
constexpr std::array left_wall{
    Knot{0.0000F, 0.0000F}, Knot{0.0063F, 0.0040F}, Knot{0.0125F, 0.0040F}, Knot{0.0188F, 0.0040F},
    Knot{0.0250F, 0.0032F}, Knot{0.0312F, 0.0027F}, Knot{0.0375F, 0.0029F}, Knot{0.0438F, 0.0032F},
    Knot{0.0500F, 0.0036F}, Knot{0.0563F, 0.0044F}, Knot{0.0625F, 0.0057F}, Knot{0.0688F, 0.0067F},
    Knot{0.0750F, 0.0065F}, Knot{0.0813F, 0.0058F}, Knot{0.0875F, 0.0060F}, Knot{0.0938F, 0.0069F},
    Knot{0.1000F, 0.0073F}, Knot{0.1063F, 0.0072F}, Knot{0.1125F, 0.0078F}, Knot{0.1188F, 0.0096F},
    Knot{0.1250F, 0.0115F}, Knot{0.1313F, 0.0128F}, Knot{0.1375F, 0.0142F}, Knot{0.1438F, 0.0159F},
    Knot{0.1500F, 0.0175F}, Knot{0.1562F, 0.0187F}, Knot{0.1625F, 0.0191F}, Knot{0.1688F, 0.0202F},
    Knot{0.1750F, 0.0228F}, Knot{0.1813F, 0.0249F}, Knot{0.1875F, 0.0257F}, Knot{0.1938F, 0.0260F},
    Knot{0.2000F, 0.0255F}, Knot{0.2063F, 0.0251F}, Knot{0.2125F, 0.0255F}, Knot{0.2188F, 0.0261F},
    Knot{0.2250F, 0.0272F}, Knot{0.2313F, 0.0284F}, Knot{0.2375F, 0.0296F}, Knot{0.2438F, 0.0303F},
    Knot{0.2500F, 0.0307F}, Knot{0.2563F, 0.0313F}, Knot{0.2625F, 0.0325F}, Knot{0.2687F, 0.0344F},
    Knot{0.2750F, 0.0365F}, Knot{0.2812F, 0.0374F}, Knot{0.2875F, 0.0375F}, Knot{0.2938F, 0.0375F},
    Knot{0.3000F, 0.0383F}, Knot{0.3063F, 0.0387F}, Knot{0.3125F, 0.0377F}, Knot{0.3188F, 0.0370F},
    Knot{0.3250F, 0.0378F}, Knot{0.3313F, 0.0391F}, Knot{0.3375F, 0.0411F}, Knot{0.3438F, 0.0441F},
    Knot{0.3500F, 0.0469F}, Knot{0.3563F, 0.0492F}, Knot{0.3625F, 0.0511F}, Knot{0.3688F, 0.0532F},
    Knot{0.3750F, 0.0549F}, Knot{0.3813F, 0.0550F}, Knot{0.3875F, 0.0550F}, Knot{0.3938F, 0.0571F},
    Knot{0.4000F, 0.0599F}, Knot{0.4062F, 0.0616F}, Knot{0.4125F, 0.0631F}, Knot{0.4188F, 0.0650F},
    Knot{0.4250F, 0.0663F}, Knot{0.4313F, 0.0680F}, Knot{0.4375F, 0.0698F}, Knot{0.4438F, 0.0722F},
    Knot{0.4500F, 0.0763F}, Knot{0.4563F, 0.0807F}, Knot{0.4625F, 0.0836F}, Knot{0.4688F, 0.0857F},
    Knot{0.4750F, 0.0875F}, Knot{0.4813F, 0.0893F}, Knot{0.4875F, 0.0908F}, Knot{0.4938F, 0.0910F},
    Knot{0.5000F, 0.0914F}, Knot{0.5062F, 0.0931F}, Knot{0.5125F, 0.0944F}, Knot{0.5188F, 0.0969F},
    Knot{0.5250F, 0.1008F}, Knot{0.5312F, 0.1026F}, Knot{0.5375F, 0.1030F}, Knot{0.5438F, 0.1046F},
    Knot{0.5500F, 0.1080F}, Knot{0.5563F, 0.1107F}, Knot{0.5625F, 0.1128F}, Knot{0.5687F, 0.1151F},
    Knot{0.5750F, 0.1158F}, Knot{0.5813F, 0.1159F}, Knot{0.5875F, 0.1182F}, Knot{0.5938F, 0.1209F},
    Knot{0.6000F, 0.1234F}, Knot{0.6063F, 0.1251F}, Knot{0.6125F, 0.1267F}, Knot{0.6188F, 0.1289F},
    Knot{0.6250F, 0.1312F}, Knot{0.6313F, 0.1336F}, Knot{0.6375F, 0.1355F}, Knot{0.6438F, 0.1400F},
    Knot{0.6500F, 0.1469F}, Knot{0.6562F, 0.1531F}, Knot{0.6625F, 0.1589F}, Knot{0.6688F, 0.1652F},
    Knot{0.6750F, 0.1725F}, Knot{0.6813F, 0.1793F}, Knot{0.6875F, 0.1838F}, Knot{0.6938F, 0.1874F},
    Knot{0.7000F, 0.1909F}, Knot{0.7063F, 0.2030F}, Knot{0.7125F, 0.2173F}, Knot{0.7188F, 0.2334F},
    Knot{0.7250F, 0.2515F}, Knot{0.7313F, 0.2705F}, Knot{0.7375F, 0.2898F}, Knot{0.7438F, 0.3034F},
    Knot{0.7500F, 0.3110F}, Knot{0.7563F, 0.3179F}, Knot{0.7625F, 0.3242F}, Knot{0.7688F, 0.3298F},
    Knot{0.7750F, 0.3354F}, Knot{0.7812F, 0.3413F}, Knot{0.7875F, 0.3480F}, Knot{0.7938F, 0.3550F},
    Knot{0.8000F, 0.3628F}, Knot{0.8063F, 0.3483F}, Knot{0.8125F, 0.3335F}, Knot{0.8188F, 0.3182F},
    Knot{0.8250F, 0.3019F}, Knot{0.8313F, 0.2852F}, Knot{0.8375F, 0.2682F}, Knot{0.8438F, 0.2504F},
    Knot{0.8500F, 0.2336F}, Knot{0.8563F, 0.2182F}, Knot{0.8625F, 0.2209F}, Knot{0.8688F, 0.2512F},
    Knot{0.8750F, 0.2814F}, Knot{0.8813F, 0.3111F}, Knot{0.8875F, 0.3409F}, Knot{0.8938F, 0.3717F},
    Knot{0.9000F, 0.4029F}, Knot{0.9062F, 0.4348F}, Knot{0.9125F, 0.4452F}, Knot{0.9188F, 0.4220F},
    Knot{0.9250F, 0.3986F}, Knot{0.9313F, 0.3746F}, Knot{0.9375F, 0.3492F}, Knot{0.9438F, 0.3372F},
    Knot{0.9500F, 0.3356F}, Knot{0.9563F, 0.3346F}, Knot{0.9625F, 0.3328F}, Knot{0.9688F, 0.3312F},
    Knot{0.9750F, 0.3316F}, Knot{0.9813F, 0.3330F}, Knot{0.9875F, 0.3344F}, Knot{0.9938F, 0.3358F},
    Knot{1.0000F, 0.3365F},
};
constexpr std::array right_wall{
    Knot{0.0000F, 1.0000F}, Knot{0.0063F, 0.9986F}, Knot{0.0125F, 0.9989F}, Knot{0.0188F, 0.9987F},
    Knot{0.0250F, 0.9982F}, Knot{0.0312F, 0.9979F}, Knot{0.0375F, 0.9972F}, Knot{0.0438F, 0.9966F},
    Knot{0.0500F, 0.9961F}, Knot{0.0563F, 0.9953F}, Knot{0.0625F, 0.9940F}, Knot{0.0688F, 0.9925F},
    Knot{0.0750F, 0.9922F}, Knot{0.0813F, 0.9922F}, Knot{0.0875F, 0.9915F}, Knot{0.0938F, 0.9904F},
    Knot{0.1000F, 0.9894F}, Knot{0.1063F, 0.9882F}, Knot{0.1125F, 0.9873F}, Knot{0.1188F, 0.9868F},
    Knot{0.1250F, 0.9864F}, Knot{0.1313F, 0.9866F}, Knot{0.1375F, 0.9871F}, Knot{0.1438F, 0.9871F},
    Knot{0.1500F, 0.9866F}, Knot{0.1562F, 0.9861F}, Knot{0.1625F, 0.9855F}, Knot{0.1688F, 0.9848F},
    Knot{0.1750F, 0.9835F}, Knot{0.1813F, 0.9829F}, Knot{0.1875F, 0.9845F}, Knot{0.1938F, 0.9862F},
    Knot{0.2000F, 0.9861F}, Knot{0.2063F, 0.9852F}, Knot{0.2125F, 0.9841F}, Knot{0.2188F, 0.9821F},
    Knot{0.2250F, 0.9802F}, Knot{0.2313F, 0.9788F}, Knot{0.2375F, 0.9768F}, Knot{0.2438F, 0.9738F},
    Knot{0.2500F, 0.9707F}, Knot{0.2563F, 0.9688F}, Knot{0.2625F, 0.9675F}, Knot{0.2687F, 0.9653F},
    Knot{0.2750F, 0.9626F}, Knot{0.2812F, 0.9610F}, Knot{0.2875F, 0.9601F}, Knot{0.2938F, 0.9582F},
    Knot{0.3000F, 0.9551F}, Knot{0.3063F, 0.9522F}, Knot{0.3125F, 0.9512F}, Knot{0.3188F, 0.9511F},
    Knot{0.3250F, 0.9509F}, Knot{0.3313F, 0.9509F}, Knot{0.3375F, 0.9496F}, Knot{0.3438F, 0.9485F},
    Knot{0.3500F, 0.9471F}, Knot{0.3563F, 0.9443F}, Knot{0.3625F, 0.9427F}, Knot{0.3688F, 0.9421F},
    Knot{0.3750F, 0.9420F}, Knot{0.3813F, 0.9428F}, Knot{0.3875F, 0.9432F}, Knot{0.3938F, 0.9419F},
    Knot{0.4000F, 0.9390F}, Knot{0.4062F, 0.9360F}, Knot{0.4125F, 0.9321F}, Knot{0.4188F, 0.9285F},
    Knot{0.4250F, 0.9262F}, Knot{0.4313F, 0.9250F}, Knot{0.4375F, 0.9233F}, Knot{0.4438F, 0.9218F},
    Knot{0.4500F, 0.9222F}, Knot{0.4563F, 0.9232F}, Knot{0.4625F, 0.9222F}, Knot{0.4688F, 0.9205F},
    Knot{0.4750F, 0.9178F}, Knot{0.4813F, 0.9137F}, Knot{0.4875F, 0.9105F}, Knot{0.4938F, 0.9096F},
    Knot{0.5000F, 0.9087F}, Knot{0.5062F, 0.9062F}, Knot{0.5125F, 0.9036F}, Knot{0.5188F, 0.9018F},
    Knot{0.5250F, 0.8999F}, Knot{0.5312F, 0.8983F}, Knot{0.5375F, 0.8972F}, Knot{0.5438F, 0.8954F},
    Knot{0.5500F, 0.8918F}, Knot{0.5563F, 0.8888F}, Knot{0.5625F, 0.8880F}, Knot{0.5687F, 0.8872F},
    Knot{0.5750F, 0.8839F}, Knot{0.5813F, 0.8797F}, Knot{0.5875F, 0.8772F}, Knot{0.5938F, 0.8752F},
    Knot{0.6000F, 0.8731F}, Knot{0.6063F, 0.8723F}, Knot{0.6125F, 0.8709F}, Knot{0.6188F, 0.8694F},
    Knot{0.6250F, 0.8637F}, Knot{0.6313F, 0.8558F}, Knot{0.6375F, 0.8471F}, Knot{0.6438F, 0.8395F},
    Knot{0.6500F, 0.8317F}, Knot{0.6562F, 0.8222F}, Knot{0.6625F, 0.8121F}, Knot{0.6688F, 0.8023F},
    Knot{0.6750F, 0.7931F}, Knot{0.6813F, 0.7843F}, Knot{0.6875F, 0.7740F}, Knot{0.6938F, 0.7644F},
    Knot{0.7000F, 0.7561F}, Knot{0.7063F, 0.7486F}, Knot{0.7125F, 0.7396F}, Knot{0.7188F, 0.7300F},
    Knot{0.7250F, 0.7204F}, Knot{0.7313F, 0.7111F}, Knot{0.7375F, 0.7017F}, Knot{0.7438F, 0.6931F},
    Knot{0.7500F, 0.6835F}, Knot{0.7563F, 0.6728F}, Knot{0.7625F, 0.6616F}, Knot{0.7688F, 0.6518F},
    Knot{0.7750F, 0.6422F}, Knot{0.7812F, 0.6324F}, Knot{0.7875F, 0.6229F}, Knot{0.7938F, 0.6134F},
    Knot{0.8000F, 0.6045F}, Knot{0.8063F, 0.5900F}, Knot{0.8125F, 0.5747F}, Knot{0.8188F, 0.5592F},
    Knot{0.8250F, 0.5433F}, Knot{0.8313F, 0.5270F}, Knot{0.8375F, 0.5119F}, Knot{0.8438F, 0.4975F},
    Knot{0.8500F, 0.4822F}, Knot{0.8563F, 0.4662F}, Knot{0.8625F, 0.4712F}, Knot{0.8688F, 0.5071F},
    Knot{0.8750F, 0.5430F}, Knot{0.8813F, 0.5793F}, Knot{0.8875F, 0.6156F}, Knot{0.8938F, 0.6525F},
    Knot{0.9000F, 0.6900F}, Knot{0.9062F, 0.7258F}, Knot{0.9125F, 0.7341F}, Knot{0.9188F, 0.7028F},
    Knot{0.9250F, 0.6711F}, Knot{0.9313F, 0.6401F}, Knot{0.9375F, 0.6102F}, Knot{0.9438F, 0.5959F},
    Knot{0.9500F, 0.5912F}, Knot{0.9563F, 0.5862F}, Knot{0.9625F, 0.5814F}, Knot{0.9688F, 0.5765F},
    Knot{0.9750F, 0.5728F}, Knot{0.9813F, 0.5692F}, Knot{0.9875F, 0.5656F}, Knot{0.9938F, 0.5621F},
    Knot{1.0000F, 0.5594F},
};
constexpr std::array floor_line{
    Knot{0.3000F, 0.9633F}, Knot{0.3080F, 0.9656F}, Knot{0.3160F, 0.9676F}, Knot{0.3240F, 0.9703F},
    Knot{0.3320F, 0.9738F}, Knot{0.3400F, 0.9769F}, Knot{0.3480F, 0.9788F}, Knot{0.3560F, 0.9794F},
    Knot{0.3640F, 0.9797F}, Knot{0.3720F, 0.9800F}, Knot{0.3800F, 0.9803F}, Knot{0.3880F, 0.9816F},
    Knot{0.3960F, 0.9843F}, Knot{0.4040F, 0.9864F}, Knot{0.4120F, 0.9884F}, Knot{0.4200F, 0.9903F},
    Knot{0.4280F, 0.9906F}, Knot{0.4360F, 0.9897F}, Knot{0.4440F, 0.9899F}, Knot{0.4520F, 0.9905F},
    Knot{0.4600F, 0.9910F}, Knot{0.4680F, 0.9916F}, Knot{0.4760F, 0.9922F}, Knot{0.4840F, 0.9914F},
    Knot{0.4920F, 0.9898F}, Knot{0.5000F, 0.9885F}, Knot{0.5080F, 0.9874F}, Knot{0.5160F, 0.9860F},
    Knot{0.5240F, 0.9846F}, Knot{0.5320F, 0.9834F}, Knot{0.5400F, 0.9810F}, Knot{0.5480F, 0.9783F},
    Knot{0.5560F, 0.9757F}, Knot{0.5640F, 0.9720F}, Knot{0.5720F, 0.9673F}, Knot{0.5800F, 0.9636F},
    Knot{0.5880F, 0.9618F}, Knot{0.5960F, 0.9604F}, Knot{0.6040F, 0.9580F}, Knot{0.6120F, 0.9552F},
    Knot{0.6200F, 0.9524F},
};

/// Piecewise-linear lookup in a table with evenly spaced keys (constant time; the hot path runs
/// for every fish every tick). Keys outside the table take the end values.
float lookup(std::span<const Knot> table, float key) noexcept {
    const float first = table.front().key, last = table.back().key;
    if (key <= first) return table.front().value;
    if (key >= last) return table.back().value;
    const float position = (key - first) / (last - first) * static_cast<float>(table.size() - 1);
    const auto i = std::min(static_cast<std::size_t>(position), table.size() - 2);
    const float weight = position - static_cast<float>(i);
    return table[i].value + weight * (table[i + 1].value - table[i].value);
}

}  // namespace

BasinSpan basin_span(const World& world, float y) noexcept {
    if (!world.basin) return {0.0F, world.size.x};
    const float depth = std::clamp(y / world.size.y, 0.0F, 1.0F);
    return {world.size.x * lookup(left_wall, depth), world.size.x * lookup(right_wall, depth)};
}

float basin_floor(const World& world, float x) noexcept {
    if (!world.basin) return world.size.y;
    const float across = std::clamp(x / world.size.x, 0.0F, 1.0F);
    return world.size.y * std::min(1.0F, lookup(floor_line, across));
}

bool inside_basin(const World& world, Vec2 position, float margin) noexcept {
    if (position.y < margin || position.y > world.size.y - margin) return false;
    const auto span = basin_span(world, position.y);
    return position.x >= span.left + margin && position.x <= span.right - margin &&
           position.y <= basin_floor(world, position.x) - margin;
}

Vec2 confine_to_basin(const World& world, Vec2 position, float margin) noexcept {
    position.y = std::clamp(position.y, 0.0F, world.size.y);
    const auto span = basin_span(world, position.y);
    const float inset = std::min(margin, (span.right - span.left) * .5F);
    position.x = std::clamp(position.x, span.left + inset, span.right - inset);
    position.y = std::min(position.y, basin_floor(world, position.x) - (world.basin ? margin : 0.0F));
    position.y = std::max(position.y, 0.0F);
    return position;
}

Vec2 basin_lair(const World& world, float depth) noexcept {
    const auto span = basin_span(world, world.size.y * depth);
    return {(span.left + span.right) * .5F, world.size.y * depth};
}

float basin_open_fraction(const World& world, float top, float bottom) noexcept {
    if (!world.basin) return 1.0F;
    // Fixed sampling grid and summation order keep the result identical on every toolchain.
    constexpr int rows = 160, columns = 400;
    int open = 0;
    for (int r = 0; r < rows; ++r) {
        const float y = world.size.y * (top + (bottom - top) * (static_cast<float>(r) + .5F) / rows);
        const auto span = basin_span(world, y);
        for (int c = 0; c < columns; ++c) {
            const float x = world.size.x * (static_cast<float>(c) + .5F) / columns;
            if (x >= span.left && x <= span.right && y <= basin_floor(world, x)) ++open;
        }
    }
    return static_cast<float>(open) / static_cast<float>(rows * columns);
}

}  // namespace abyss
