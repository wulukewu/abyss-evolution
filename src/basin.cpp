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
// in through the twilight zone into a canyon mouth at 76% depth, and the canyon winds left, right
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
    Knot{0.5750F, 0.1165F}, Knot{0.5813F, 0.1176F}, Knot{0.5875F, 0.1208F}, Knot{0.5938F, 0.1244F},
    Knot{0.6000F, 0.1278F}, Knot{0.6063F, 0.1305F}, Knot{0.6125F, 0.1330F}, Knot{0.6188F, 0.1361F},
    Knot{0.6250F, 0.1417F}, Knot{0.6313F, 0.1478F}, Knot{0.6375F, 0.1535F}, Knot{0.6438F, 0.1582F},
    Knot{0.6500F, 0.1632F}, Knot{0.6562F, 0.1673F}, Knot{0.6625F, 0.1720F}, Knot{0.6688F, 0.1786F},
    Knot{0.6750F, 0.1863F}, Knot{0.6813F, 0.1934F}, Knot{0.6875F, 0.1981F}, Knot{0.6938F, 0.2021F},
    Knot{0.7000F, 0.2059F}, Knot{0.7063F, 0.2110F}, Knot{0.7125F, 0.2183F}, Knot{0.7188F, 0.2273F},
    Knot{0.7250F, 0.2384F}, Knot{0.7313F, 0.2503F}, Knot{0.7375F, 0.2627F}, Knot{0.7438F, 0.2751F},
    Knot{0.7500F, 0.2868F}, Knot{0.7563F, 0.2973F}, Knot{0.7625F, 0.3021F}, Knot{0.7688F, 0.3060F},
    Knot{0.7750F, 0.3130F}, Knot{0.7812F, 0.3220F}, Knot{0.7875F, 0.3312F}, Knot{0.7938F, 0.3386F},
    Knot{0.8000F, 0.3428F}, Knot{0.8063F, 0.3360F}, Knot{0.8125F, 0.3158F}, Knot{0.8188F, 0.2866F},
    Knot{0.8250F, 0.2519F}, Knot{0.8313F, 0.2169F}, Knot{0.8375F, 0.1858F}, Knot{0.8438F, 0.1627F},
    Knot{0.8500F, 0.1536F}, Knot{0.8563F, 0.1640F}, Knot{0.8625F, 0.1909F}, Knot{0.8688F, 0.2292F},
    Knot{0.8750F, 0.2745F}, Knot{0.8813F, 0.3213F}, Knot{0.8875F, 0.3653F}, Knot{0.8938F, 0.4020F},
    Knot{0.9000F, 0.4262F}, Knot{0.9062F, 0.4328F}, Knot{0.9125F, 0.4129F}, Knot{0.9188F, 0.3723F},
    Knot{0.9250F, 0.3239F}, Knot{0.9313F, 0.2800F}, Knot{0.9375F, 0.2523F}, Knot{0.9438F, 0.2513F},
    Knot{0.9500F, 0.2680F}, Knot{0.9563F, 0.2923F}, Knot{0.9625F, 0.3140F}, Knot{0.9688F, 0.3255F},
    Knot{0.9750F, 0.3274F}, Knot{0.9813F, 0.3312F}, Knot{0.9875F, 0.3357F}, Knot{0.9938F, 0.3397F},
    Knot{1.0000F, 0.3415F},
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
    Knot{0.6250F, 0.8651F}, Knot{0.6313F, 0.8589F}, Knot{0.6375F, 0.8519F}, Knot{0.6438F, 0.8461F},
    Knot{0.6500F, 0.8399F}, Knot{0.6562F, 0.8322F}, Knot{0.6625F, 0.8230F}, Knot{0.6688F, 0.8129F},
    Knot{0.6750F, 0.8034F}, Knot{0.6813F, 0.7948F}, Knot{0.6875F, 0.7871F}, Knot{0.6938F, 0.7801F},
    Knot{0.7000F, 0.7745F}, Knot{0.7063F, 0.7687F}, Knot{0.7125F, 0.7615F}, Knot{0.7188F, 0.7538F},
    Knot{0.7250F, 0.7460F}, Knot{0.7313F, 0.7385F}, Knot{0.7375F, 0.7310F}, Knot{0.7438F, 0.7231F},
    Knot{0.7500F, 0.7153F}, Knot{0.7563F, 0.7054F}, Knot{0.7625F, 0.6984F}, Knot{0.7688F, 0.6924F},
    Knot{0.7750F, 0.6816F}, Knot{0.7812F, 0.6683F}, Knot{0.7875F, 0.6560F}, Knot{0.7938F, 0.6470F},
    Knot{0.8000F, 0.6445F}, Knot{0.8063F, 0.6390F}, Knot{0.8125F, 0.6218F}, Knot{0.8188F, 0.5971F},
    Knot{0.8250F, 0.5683F}, Knot{0.8313F, 0.5392F}, Knot{0.8375F, 0.5148F}, Knot{0.8438F, 0.4985F},
    Knot{0.8500F, 0.4922F}, Knot{0.8563F, 0.5045F}, Knot{0.8625F, 0.5383F}, Knot{0.8688F, 0.5870F},
    Knot{0.8750F, 0.6444F}, Knot{0.8813F, 0.7046F}, Knot{0.8875F, 0.7611F}, Knot{0.8938F, 0.8083F},
    Knot{0.9000F, 0.8397F}, Knot{0.9062F, 0.8466F}, Knot{0.9125F, 0.8185F}, Knot{0.9188F, 0.7648F},
    Knot{0.9250F, 0.7011F}, Knot{0.9313F, 0.6445F}, Knot{0.9375F, 0.6116F}, Knot{0.9438F, 0.6086F},
    Knot{0.9500F, 0.6070F}, Knot{0.9563F, 0.6041F}, Knot{0.9625F, 0.6017F}, Knot{0.9688F, 0.6005F},
    Knot{0.9750F, 0.5979F}, Knot{0.9813F, 0.5916F}, Knot{0.9875F, 0.5840F}, Knot{0.9938F, 0.5773F},
    Knot{1.0000F, 0.5744F},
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
