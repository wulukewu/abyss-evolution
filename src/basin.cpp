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
// in through the twilight zone and funnel steeply below 75% depth into the abyss holding the
// Leviathan (lair at 95.5% depth); layered offsets give rugged outcrops and bays.
constexpr std::array left_wall{
    Knot{0.0000F, 0.0000F}, Knot{0.0104F, 0.0033F}, Knot{0.0208F, 0.0026F}, Knot{0.0312F, 0.0030F},
    Knot{0.0417F, 0.0034F}, Knot{0.0521F, 0.0025F}, Knot{0.0625F, 0.0026F}, Knot{0.0729F, 0.0042F},
    Knot{0.0833F, 0.0059F}, Knot{0.0938F, 0.0070F}, Knot{0.1042F, 0.0074F}, Knot{0.1146F, 0.0073F},
    Knot{0.1250F, 0.0072F}, Knot{0.1354F, 0.0081F}, Knot{0.1458F, 0.0097F}, Knot{0.1562F, 0.0111F},
    Knot{0.1667F, 0.0137F}, Knot{0.1771F, 0.0185F}, Knot{0.1875F, 0.0235F}, Knot{0.1979F, 0.0259F},
    Knot{0.2083F, 0.0283F}, Knot{0.2188F, 0.0324F}, Knot{0.2292F, 0.0363F}, Knot{0.2396F, 0.0381F},
    Knot{0.2500F, 0.0398F}, Knot{0.2604F, 0.0429F}, Knot{0.2708F, 0.0455F}, Knot{0.2812F, 0.0461F},
    Knot{0.2917F, 0.0463F}, Knot{0.3021F, 0.0470F}, Knot{0.3125F, 0.0472F}, Knot{0.3229F, 0.0458F},
    Knot{0.3333F, 0.0442F}, Knot{0.3438F, 0.0454F}, Knot{0.3542F, 0.0479F}, Knot{0.3646F, 0.0480F},
    Knot{0.3750F, 0.0480F}, Knot{0.3854F, 0.0502F}, Knot{0.3958F, 0.0532F}, Knot{0.4062F, 0.0561F},
    Knot{0.4167F, 0.0598F}, Knot{0.4271F, 0.0634F}, Knot{0.4375F, 0.0665F}, Knot{0.4479F, 0.0677F},
    Knot{0.4583F, 0.0688F}, Knot{0.4688F, 0.0735F}, Knot{0.4792F, 0.0785F}, Knot{0.4896F, 0.0818F},
    Knot{0.5000F, 0.0841F}, Knot{0.5104F, 0.0863F}, Knot{0.5208F, 0.0880F}, Knot{0.5312F, 0.0905F},
    Knot{0.5417F, 0.0936F}, Knot{0.5521F, 0.0985F}, Knot{0.5625F, 0.1045F}, Knot{0.5729F, 0.1107F},
    Knot{0.5833F, 0.1162F}, Knot{0.5938F, 0.1217F}, Knot{0.6042F, 0.1261F}, Knot{0.6146F, 0.1303F},
    Knot{0.6250F, 0.1334F}, Knot{0.6354F, 0.1345F}, Knot{0.6458F, 0.1382F}, Knot{0.6562F, 0.1460F},
    Knot{0.6667F, 0.1535F}, Knot{0.6771F, 0.1581F}, Knot{0.6875F, 0.1628F}, Knot{0.6979F, 0.1688F},
    Knot{0.7083F, 0.1758F}, Knot{0.7188F, 0.1850F}, Knot{0.7292F, 0.1945F}, Knot{0.7396F, 0.2031F},
    Knot{0.7500F, 0.2107F}, Knot{0.7604F, 0.2180F}, Knot{0.7708F, 0.2273F}, Knot{0.7812F, 0.2338F},
    Knot{0.7917F, 0.2400F}, Knot{0.8021F, 0.2488F}, Knot{0.8125F, 0.2573F}, Knot{0.8229F, 0.2648F},
    Knot{0.8333F, 0.2723F}, Knot{0.8438F, 0.2803F}, Knot{0.8542F, 0.2892F}, Knot{0.8646F, 0.2964F},
    Knot{0.8750F, 0.3026F}, Knot{0.8854F, 0.3117F}, Knot{0.8958F, 0.3217F}, Knot{0.9062F, 0.3296F},
    Knot{0.9167F, 0.3370F}, Knot{0.9271F, 0.3453F}, Knot{0.9375F, 0.3537F}, Knot{0.9479F, 0.3586F},
    Knot{0.9583F, 0.3628F}, Knot{0.9688F, 0.3684F}, Knot{0.9792F, 0.3740F}, Knot{0.9896F, 0.3813F},
    Knot{1.0000F, 0.3869F},
};
constexpr std::array right_wall{
    Knot{0.0000F, 1.0000F}, Knot{0.0104F, 0.9977F}, Knot{0.0208F, 0.9975F}, Knot{0.0312F, 0.9979F},
    Knot{0.0417F, 0.9984F}, Knot{0.0521F, 0.9990F}, Knot{0.0625F, 0.9991F}, Knot{0.0729F, 0.9978F},
    Knot{0.0833F, 0.9965F}, Knot{0.0938F, 0.9959F}, Knot{0.1042F, 0.9953F}, Knot{0.1146F, 0.9946F},
    Knot{0.1250F, 0.9935F}, Knot{0.1354F, 0.9909F}, Knot{0.1458F, 0.9887F}, Knot{0.1562F, 0.9882F},
    Knot{0.1667F, 0.9874F}, Knot{0.1771F, 0.9858F}, Knot{0.1875F, 0.9842F}, Knot{0.1979F, 0.9822F},
    Knot{0.2083F, 0.9802F}, Knot{0.2188F, 0.9775F}, Knot{0.2292F, 0.9748F}, Knot{0.2396F, 0.9733F},
    Knot{0.2500F, 0.9719F}, Knot{0.2604F, 0.9695F}, Knot{0.2708F, 0.9677F}, Knot{0.2812F, 0.9647F},
    Knot{0.2917F, 0.9612F}, Knot{0.3021F, 0.9584F}, Knot{0.3125F, 0.9556F}, Knot{0.3229F, 0.9528F},
    Knot{0.3333F, 0.9494F}, Knot{0.3438F, 0.9436F}, Knot{0.3542F, 0.9378F}, Knot{0.3646F, 0.9329F},
    Knot{0.3750F, 0.9284F}, Knot{0.3854F, 0.9243F}, Knot{0.3958F, 0.9204F}, Knot{0.4062F, 0.9171F},
    Knot{0.4167F, 0.9148F}, Knot{0.4271F, 0.9150F}, Knot{0.4375F, 0.9152F}, Knot{0.4479F, 0.9139F},
    Knot{0.4583F, 0.9130F}, Knot{0.4688F, 0.9130F}, Knot{0.4792F, 0.9118F}, Knot{0.4896F, 0.9085F},
    Knot{0.5000F, 0.9042F}, Knot{0.5104F, 0.9013F}, Knot{0.5208F, 0.8990F}, Knot{0.5312F, 0.8984F},
    Knot{0.5417F, 0.8976F}, Knot{0.5521F, 0.8925F}, Knot{0.5625F, 0.8864F}, Knot{0.5729F, 0.8827F},
    Knot{0.5833F, 0.8790F}, Knot{0.5938F, 0.8745F}, Knot{0.6042F, 0.8702F}, Knot{0.6146F, 0.8651F},
    Knot{0.6250F, 0.8589F}, Knot{0.6354F, 0.8527F}, Knot{0.6458F, 0.8476F}, Knot{0.6562F, 0.8441F},
    Knot{0.6667F, 0.8425F}, Knot{0.6771F, 0.8429F}, Knot{0.6875F, 0.8404F}, Knot{0.6979F, 0.8336F},
    Knot{0.7083F, 0.8254F}, Knot{0.7188F, 0.8192F}, Knot{0.7292F, 0.8130F}, Knot{0.7396F, 0.8052F},
    Knot{0.7500F, 0.7988F}, Knot{0.7604F, 0.7918F}, Knot{0.7708F, 0.7840F}, Knot{0.7812F, 0.7776F},
    Knot{0.7917F, 0.7716F}, Knot{0.8021F, 0.7649F}, Knot{0.8125F, 0.7543F}, Knot{0.8229F, 0.7433F},
    Knot{0.8333F, 0.7323F}, Knot{0.8438F, 0.7208F}, Knot{0.8542F, 0.7103F}, Knot{0.8646F, 0.7044F},
    Knot{0.8750F, 0.6988F}, Knot{0.8854F, 0.6900F}, Knot{0.8958F, 0.6824F}, Knot{0.9062F, 0.6775F},
    Knot{0.9167F, 0.6732F}, Knot{0.9271F, 0.6704F}, Knot{0.9375F, 0.6696F}, Knot{0.9479F, 0.6671F},
    Knot{0.9583F, 0.6637F}, Knot{0.9688F, 0.6589F}, Knot{0.9792F, 0.6535F}, Knot{0.9896F, 0.6491F},
    Knot{1.0000F, 0.6454F},
};
constexpr std::array floor_line{
    Knot{0.3350F, 0.9159F}, Knot{0.3432F, 0.9194F}, Knot{0.3515F, 0.9265F}, Knot{0.3598F, 0.9318F},
    Knot{0.3680F, 0.9350F}, Knot{0.3763F, 0.9409F}, Knot{0.3845F, 0.9490F}, Knot{0.3928F, 0.9564F},
    Knot{0.4010F, 0.9617F}, Knot{0.4093F, 0.9671F}, Knot{0.4175F, 0.9721F}, Knot{0.4258F, 0.9749F},
    Knot{0.4340F, 0.9769F}, Knot{0.4423F, 0.9799F}, Knot{0.4505F, 0.9838F}, Knot{0.4587F, 0.9818F},
    Knot{0.4670F, 0.9778F}, Knot{0.4753F, 0.9738F}, Knot{0.4835F, 0.9741F}, Knot{0.4918F, 0.9786F},
    Knot{0.5000F, 0.9829F}, Knot{0.5083F, 0.9860F}, Knot{0.5165F, 0.9844F}, Knot{0.5248F, 0.9829F},
    Knot{0.5330F, 0.9842F}, Knot{0.5413F, 0.9857F}, Knot{0.5495F, 0.9886F}, Knot{0.5577F, 0.9915F},
    Knot{0.5660F, 0.9936F}, Knot{0.5743F, 0.9920F}, Knot{0.5825F, 0.9869F}, Knot{0.5908F, 0.9801F},
    Knot{0.5990F, 0.9724F}, Knot{0.6073F, 0.9658F}, Knot{0.6155F, 0.9590F}, Knot{0.6238F, 0.9529F},
    Knot{0.6320F, 0.9446F}, Knot{0.6402F, 0.9361F}, Knot{0.6485F, 0.9313F}, Knot{0.6568F, 0.9269F},
    Knot{0.6650F, 0.9251F},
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

}  // namespace abyss
