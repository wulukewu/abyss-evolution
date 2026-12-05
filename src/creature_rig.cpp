#include "creature_rig.hpp"

#include <algorithm>
#include <cmath>

namespace abyss {

/// One flapping fin: a capsule from its base (anchor) to its tip, in normalized sprite coordinates.
struct FinSpec {
    float ax, ay;        ///< Base of the fin on the body (stays fixed).
    float tx, ty;        ///< Free tip of the fin.
    float half_width;    ///< Capsule radius; vertices fade out smoothly toward this distance.
    float amplitude;     ///< Tip displacement as a fraction of fin length.
    float rate;          ///< Flap frequency multiplier.
};

/// Lower-jaw hinge: the mouth line runs from the hinge to the mouth tip; everything below it swings.
struct JawSpec {
    float hx, hy;        ///< Hinge point.
    float mx, my;        ///< Front end of the mouth line (decides the line direction and length).
    float closed;        ///< Jaw angle when idle in radians (positive swings the chin down).
    float open;          ///< Jaw angle at full gape.
    float softness;      ///< Width of the soft weight band below the mouth line, sprite units.
    float depth;         ///< How far below the mouth line the jaw reaches before its weight fades out.
};

/// Measured rig data for one species. A species without an entry still gets the body wave.
struct RigSpec {
    float tail_start = .85F;   ///< Normalized x below which the swim wave starts building up toward the tail.
    float amplitude = 1;       ///< Body wave amplitude multiplier.
    float pivot = .55F;        ///< Normalized x about which lunge squash and stretch scale.
    unsigned windup_ticks = 30;///< Windup duration the attack progress is normalized against.
    int fin_count = 0;
    std::array<FinSpec, CreatureRig::max_fins> fins{};
    bool has_jaw = false;
    JawSpec jaw{};
};

namespace {

constexpr auto species_count = static_cast<std::size_t>(Species::count);

constexpr std::size_t index_of(Species s) { return static_cast<std::size_t>(s); }

// Fin helpers: dorsal ripples slowly, pectorals flap hardest, pelvic/anal fins follow loosely.
constexpr FinSpec dorsal(float ax, float ay, float tx, float ty, float hw) { return {ax, ay, tx, ty, hw, .12F, .9F}; }
constexpr FinSpec pectoral(float ax, float ay, float tx, float ty, float hw) { return {ax, ay, tx, ty, hw, .26F, 1.15F}; }
constexpr FinSpec lower(float ax, float ay, float tx, float ty, float hw) { return {ax, ay, tx, ty, hw, .18F, 1.0F}; }

// Regions below were measured from assets/art/source/<species>.png after tracing: the polygons of
// creatures.bin were rendered with a 0.1 / 0.05 coordinate grid and fin bases, tips and the jaw
// hinge were read off that grid (normalized sprite space, x tail 0 to nose 1, y centred).
constexpr std::array<RigSpec, species_count> specs = [] {
    std::array<RigSpec, species_count> table{};
    table[index_of(Species::player)] = {.fin_count = 4, .fins = {dorsal(.50F, -.15F, .52F, -.25F, .10F),
        pectoral(.57F, .05F, .70F, .09F, .05F), lower(.27F, .10F, .40F, .14F, .06F),
        lower(.56F, .17F, .52F, .25F, .07F)}};
    table[index_of(Species::shoal)] = {.fin_count = 4, .fins = {dorsal(.52F, -.12F, .52F, -.20F, .08F),
        pectoral(.62F, .075F, .75F, .09F, .035F), lower(.33F, .10F, .40F, .125F, .04F),
        lower(.52F, .14F, .55F, .19F, .05F)}};
    table[index_of(Species::lanternfish)] = {.fin_count = 4, .fins = {dorsal(.50F, -.20F, .48F, -.27F, .10F),
        pectoral(.52F, .00F, .66F, .06F, .05F), lower(.27F, .11F, .31F, .19F, .06F),
        lower(.58F, .20F, .57F, .27F, .06F)}};
    table[index_of(Species::shallow_hunter)] = {.fin_count = 4, .fins = {dorsal(.46F, -.15F, .50F, -.28F, .17F),
        pectoral(.44F, .01F, .60F, .11F, .06F), lower(.28F, .10F, .35F, .14F, .05F),
        lower(.58F, .19F, .57F, .29F, .07F)},
        .has_jaw = true, .jaw = {.82F, .11F, 1.0F, .055F, 0.F, .46F, .012F, .13F}};
    table[index_of(Species::barracuda)] = {.tail_start = .9F, .amplitude = .8F, .fin_count = 5,
        .fins = {dorsal(.34F, -.05F, .30F, -.12F, .05F), dorsal(.59F, -.05F, .60F, -.12F, .04F),
                 pectoral(.62F, .03F, .72F, .04F, .025F), lower(.31F, .04F, .30F, .11F, .04F),
                 lower(.63F, .07F, .64F, .12F, .03F)},
        .has_jaw = true, .jaw = {.82F, .03F, 1.0F, .03F, 0.F, .30F, .008F, .05F}};
    table[index_of(Species::angler)] = {.fin_count = 4, .fins = {dorsal(.45F, -.14F, .43F, -.26F, .14F),
        pectoral(.42F, .01F, .52F, .07F, .05F), lower(.28F, .09F, .31F, .15F, .05F),
        lower(.52F, .19F, .50F, .27F, .06F)},
        .has_jaw = true, .jaw = {.64F, .105F, .93F, .115F, -.10F, .42F, .012F, .16F}};
    // The gulper has no fins; its long whip tail gets a larger, earlier wave. Its art is drawn gaping,
    // so a negative idle angle swings the lower jaw up to close the mouth.
    table[index_of(Species::gulper)] = {.tail_start = .78F, .amplitude = 1.6F, .fin_count = 0, .fins = {},
        .has_jaw = true, .jaw = {.76F, .05F, .98F, .06F, -.22F, .28F, .014F, .20F}};
    table[index_of(Species::leviathan)].windup_ticks = Simulation::leviathan_windup;
    return table;
}();

float smoothstep(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

float lerp(float a, float b, float t) { return a + (b - a) * t; }

}  // namespace

CreatureRig::CreatureRig(const Agent& fish, float time, bool upright, float width)
    : spec_(&specs[index_of(fish.species)]), upright_(upright), width_(width) {
    const auto& spec = *spec_;
    const float speed2 = fish.velocity.x * fish.velocity.x + fish.velocity.y * fish.velocity.y;
    const float speed_length = std::sqrt(speed2);
    const float speed = std::min(1.0F, speed_length / 230.0F);
    const float id_phase = static_cast<float>(fish.id % 41) * .67F;
    const float phase = time * 6.3F + id_phase;
    upright_phase_ = phase;
    if (upright) return;

    // Attack pose: jaw gape and length stretch from the telegraphed attack phase.
    float gape = 0, stretch = 1;
    const unsigned ticks = fish.attack.ticks;
    switch (fish.attack.phase) {
    case AttackPhase::idle:
        break;
    case AttackPhase::windup: {
        const float progress = 1.0F - std::min(1.0F, static_cast<float>(ticks) / static_cast<float>(spec.windup_ticks));
        const float eased = smoothstep(0, 1, progress);
        gape = .55F * eased;
        stretch = 1 - .08F * eased;
        break;
    }
    case AttackPhase::lunge: {
        const float progress = 1.0F - std::min(1.0F, static_cast<float>(ticks) / Simulation::lunge_ticks);
        const float eased = smoothstep(0, .25F, progress);
        gape = lerp(.55F, 1.0F, eased);
        stretch = lerp(.92F, 1.10F, eased);
        break;
    }
    case AttackPhase::recovery: {
        const float eased = smoothstep(0, 1, std::min(1.0F, static_cast<float>(ticks) / Simulation::lunge_recovery));
        gape = eased;
        stretch = 1 + .10F * eased;
        break;
    }
    }
    stretch_ = stretch;
    squash_y_ = 1 / std::sqrt(stretch);
    pivot_x_ = spec.pivot;
    if (spec.has_jaw) {
        jaw_angle_ = lerp(spec.jaw.closed, spec.jaw.open, gape);
        jaw_cos_ = std::cos(jaw_angle_);
        jaw_sin_ = std::sin(jaw_angle_);
    }

    // Turning: the tail trails the velocity, so velocity off the facing axis bends the tail toward the turn.
    const Vec2 forward = fish.facing;
    const Vec2 down = Vec2{-forward.y, forward.x} * (forward.x < 0 ? -1.0F : 1.0F);
    float lateral = 0;
    if (speed_length > 8) {
        lateral = std::clamp((fish.velocity.x * down.x + fish.velocity.y * down.y) / speed_length, -.7F, .7F);
        lateral *= std::min(1.0F, speed_length / 60.0F);
    }
    turn_bend_ = -lateral * .075F;

    // Travelling body wave sampled along the body; amplitude grows toward the tail, wavelength shortens
    // with speed. The wave frequency itself stays constant: a stateless phase cannot change frequency.
    tail_start_ = spec.tail_start;
    const float stun = fish.paralysis_ticks != 0 ? .35F : 1.0F;
    const float amplitude = spec.amplitude * stun * (.028F + .064F * speed);
    const float wavenumber = 3.0F + 2.2F * speed;
    for (int i = 0; i < wave_samples; ++i) {
        const float x = static_cast<float>(i) / (wave_samples - 1);
        const float build = std::clamp((tail_start_ - x) / tail_start_, 0.0F, 1.0F);
        const float envelope = build * std::sqrt(build);
        const float travelling = std::sin(phase - wavenumber * (1 - x));
        const float head = smoothstep(.6F, 1.0F, x) * -.22F * std::sin(phase);
        wave_[static_cast<std::size_t>(i)] = amplitude * (envelope * travelling + head) + turn_bend_ * envelope;
    }

    // Fin flaps: one sine/cosine pair per fin; the ripple along the fin is a linear phase lead in deform().
    const float fin_gain = (1 + .5F * speed) * stun;
    for (int i = 0; i < spec.fin_count; ++i) {
        const auto& fin = spec.fins[static_cast<std::size_t>(i)];
        const float fin_phase = time * 5.2F * fin.rate + id_phase + static_cast<float>(i) * 1.3F;
        const float length = std::hypot(fin.tx - fin.ax, fin.ty - fin.ay);
        fins_[static_cast<std::size_t>(i)] = {std::sin(fin_phase), std::cos(fin_phase),
                                              fin.amplitude * length * fin_gain};
    }
}

Vector2 CreatureRig::deform(Vector2 p) const {
    if (upright_) {
        // Generic rule for bell and tentacle forms: tentacles trail and ripple below the body centre,
        // the bell breathes slightly. Computed in body units like the original art transform.
        const float below = std::max(0.0F, p.y * width_);
        p.x += std::sin(upright_phase_ * .8F + below * 2.6F) * .16F * below / width_;
        p.y *= 1 + .04F * std::sin(upright_phase_ * .5F);
        return p;
    }
    const auto& spec = *spec_;
    const float base_x = p.x;
    float x = p.x, y = p.y;

    // Lower jaw: rotate vertices below the mouth line about the hinge, with a soft band at the line.
    if (spec.has_jaw && jaw_angle_ != 0) {
        const auto& jaw = spec.jaw;
        const float dx = jaw.mx - jaw.hx, dy = jaw.my - jaw.hy;
        const float length = std::hypot(dx, dy);
        const float ux = dx / length, uy = dy / length;
        const float qx = x - jaw.hx, qy = y - jaw.hy;
        const float along = qx * ux + qy * uy;
        const float below = ux * qy - uy * qx;
        const float weight = smoothstep(-jaw.softness * .25F, jaw.softness, below) *
                             smoothstep(-.03F, .35F * length, along) *
                             (1 - smoothstep(.55F * jaw.depth, jaw.depth, below));
        if (weight > 0) {
            const float c = weight >= 1 ? jaw_cos_ : std::cos(jaw_angle_ * weight);
            const float s = weight >= 1 ? jaw_sin_ : std::sin(jaw_angle_ * weight);
            x = jaw.hx + c * qx - s * qy;
            y = jaw.hy + s * qx + c * qy;
        }
    }

    // Fins: capsule regions displaced perpendicular to the fin axis, zero at the base and growing to the tip.
    for (int i = 0; i < spec.fin_count; ++i) {
        const auto& fin = spec.fins[static_cast<std::size_t>(i)];
        const float margin = fin.half_width + .02F;
        if (base_x < std::min(fin.ax, fin.tx) - margin || base_x > std::max(fin.ax, fin.tx) + margin) continue;
        if (p.y < std::min(fin.ay, fin.ty) - margin || p.y > std::max(fin.ay, fin.ty) + margin) continue;
        const float ex = fin.tx - fin.ax, ey = fin.ty - fin.ay;
        const float length2 = ex * ex + ey * ey;
        const float qx = base_x - fin.ax, qy = p.y - fin.ay;
        const float along = (qx * ex + qy * ey) / length2;
        const float clamped = std::clamp(along, 0.0F, 1.0F);
        const float distance = std::hypot(qx - ex * clamped, qy - ey * clamped);
        const float weight = (1 - smoothstep(.55F * fin.half_width, fin.half_width, distance)) *
                             smoothstep(.05F, .85F, along);
        if (weight <= 0) continue;
        const auto& frame = fins_[static_cast<std::size_t>(i)];
        const float length = std::sqrt(length2);
        const float ripple = frame.sin_phase + 1.1F * std::clamp(along, 0.0F, 1.0F) * frame.cos_phase;
        const float push = frame.amplitude * weight * ripple;
        x += -ey / length * push;
        y += ex / length * push;
    }

    // Lunge squash and stretch along the body about the pivot.
    x = spec.pivot + (x - spec.pivot) * stretch_;
    y *= squash_y_;

    // Swim wave: linear lookup of the precomputed samples along the body.
    const float position = std::clamp(base_x, 0.0F, 1.0F) * (wave_samples - 1);
    const int low = std::min(static_cast<int>(position), wave_samples - 2);
    y += lerp(wave_[static_cast<std::size_t>(low)], wave_[static_cast<std::size_t>(low) + 1],
              position - static_cast<float>(low));
    return {x, y};
}

}  // namespace abyss
