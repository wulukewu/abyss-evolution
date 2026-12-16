#include "creature_rig.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace abyss {

/// One flapping fin: a capsule from its base (anchor) to its tip, in normalized sprite coordinates.
struct FinSpec {
    float ax;            ///< Base x of the fin on the body (stays fixed).
    float ay;            ///< Base y of the fin on the body.
    float tx;            ///< Free tip x of the fin.
    float ty;            ///< Free tip y of the fin.
    float half_width;    ///< Capsule radius; vertices fade out smoothly toward this distance.
    float amplitude;     ///< Tip displacement as a fraction of fin length.
    float rate;          ///< Flap frequency multiplier.
};

/// Lower-jaw hinge: the mouth line runs from the hinge to the mouth tip; everything below it swings.
struct JawSpec {
    float hx;            ///< Hinge point x.
    float hy;            ///< Hinge point y.
    float mx;            ///< Front end x of the mouth line (with my, decides the line direction and length).
    float my;            ///< Front end y of the mouth line.
    float closed;        ///< Jaw angle when idle in radians (positive swings the chin down).
    float open;          ///< Jaw angle at full gape.
    float softness;      ///< Width of the soft weight band below the mouth line, sprite units.
    float depth;         ///< How far below the mouth line the jaw reaches before its weight fades out.
    float rest_gap = 0;  ///< Art already shows the jaws apart by this angle (radians): the interior starts that far above the line.
};

/// Angler lure stalk: everything above the head line swings about a pivot at the stalk root.
struct LureSpec {
    float px;            ///< Pivot x at the stalk root on top of the head.
    float py;            ///< Pivot y at the stalk root.
    float line_y;        ///< Head top line height at x = px; vertices above it belong to the stalk and bulb.
    float slope;         ///< How fast the head top line descends toward the nose (sprite y per sprite x).
    float amplitude;     ///< Peak swing angle in radians.
    float bulb_x;        ///< Centre x of the glowing bulb at rest (warm emissive patch of the trace).
    float bulb_y;        ///< Centre y of the glowing bulb at rest.
};

/// Which procedural rule an upright (non-mirrored) species uses.
enum class UprightKind { generic, jelly, octopus };

/// Measured rig data for one species. A species without an entry still gets the body wave.
struct RigSpec {
    float tail_start = .85F;   ///< Normalized x below which the swim wave starts building up toward the tail.
    float amplitude = 1;       ///< Body wave amplitude multiplier.
    float pivot = .55F;        ///< Normalized x about which lunge squash and stretch scale.
    unsigned windup_ticks = 30;///< Windup duration the attack progress is normalized against.
    int fin_count = 0;         ///< Number of leading entries of fins in use.
    std::array<FinSpec, CreatureRig::max_fins> fins{}; ///< Flapping fins; only the first fin_count are valid.
    bool has_jaw = false;      ///< Whether jaw describes a hinged lower jaw.
    JawSpec jaw{};             ///< Lower-jaw hinge, valid when has_jaw is set.
    bool has_lure = false;     ///< Whether lure describes an angler lure stalk.
    LureSpec lure{};           ///< Lure stalk, valid when has_lure is set.
    UprightKind upright = UprightKind::generic; ///< Procedural rule for upright species.
};

namespace {

constexpr auto species_count = static_cast<std::size_t>(Species::count);

constexpr std::size_t index_of(Species s) { return static_cast<std::size_t>(s); }

// Fin helpers: dorsal ripples slowly, pectorals flap hardest, pelvic/anal fins follow loosely.
constexpr FinSpec dorsal(float ax, float ay, float tx, float ty, float hw) { return {ax, ay, tx, ty, hw, .12F, .9F}; }
constexpr FinSpec pectoral(float ax, float ay, float tx, float ty, float hw) { return {ax, ay, tx, ty, hw, .26F, 1.15F}; }
constexpr FinSpec lower(float ax, float ay, float tx, float ty, float hw) { return {ax, ay, tx, ty, hw, .18F, 1.0F}; }

// Regions below were measured from assets/art/source/<species>.png after tracing: the polygons of
// creatures.bin were rendered with a 0.1 / 0.05 (and 0.02 for mouths) coordinate grid and fin bases,
// tips, mouth hinges and arm regions were read off that grid (normalized sprite space, x tail 0 to nose 1,
// y centred on the sprite bounding box, positive down). Re-measure after replacing any source image.
// `fin(...)` is a free capsule: base, tip, radius, tip displacement as a fraction of length, rate.
constexpr FinSpec fin(float ax, float ay, float tx, float ty, float hw, float amplitude, float rate) {
    return {ax, ay, tx, ty, hw, amplitude, rate};
}

constexpr std::array<RigSpec, species_count> specs = [] {
    std::array<RigSpec, species_count> table{};
    table[index_of(Species::player)] = {.fin_count = 4, .fins = {dorsal(.57F, -.12F, .49F, -.22F, .09F),
        pectoral(.55F, .04F, .72F, .08F, .06F), lower(.44F, .115F, .31F, .18F, .06F),
        lower(.68F, .14F, .58F, .20F, .05F)}};
    table[index_of(Species::shoal)] = {.fin_count = 4, .fins = {dorsal(.56F, -.09F, .49F, -.17F, .07F),
        pectoral(.69F, .045F, .78F, .06F, .03F), lower(.40F, .095F, .30F, .125F, .04F),
        lower(.62F, .115F, .54F, .16F, .035F)}};
    // Segmented body: a gentle wave from the tail half only; the tail fan, antennae and leg groups flap.
    table[index_of(Species::shrimp)] = {.tail_start = .6F, .amplitude = .5F, .pivot = .6F, .fin_count = 5,
        .fins = {fin(.17F, .07F, .04F, .13F, .08F, .22F, 1.2F), fin(.72F, -.07F, .97F, -.17F, .035F, .15F, .6F),
                 fin(.74F, -.05F, .97F, -.05F, .03F, .15F, .75F), fin(.40F, .08F, .37F, .17F, .08F, .12F, 1.4F),
                 fin(.58F, .08F, .58F, .16F, .08F, .12F, 1.4F)}};
    // Round body: the wave only builds in the rear half; pectoral and tail fans do the swimming.
    table[index_of(Species::puffer)] = {.tail_start = .45F, .amplitude = .6F, .fin_count = 3,
        .fins = {fin(.17F, .02F, .03F, .03F, .13F, .2F, 1.1F), fin(.44F, .02F, .62F, .00F, .09F, .25F, 1.3F),
                 fin(.46F, .33F, .43F, .40F, .05F, .15F, 1.0F)}};
    table[index_of(Species::lanternfish)] = {.fin_count = 4, .fins = {dorsal(.56F, -.09F, .49F, -.155F, .08F),
        pectoral(.67F, .03F, .77F, .05F, .045F), lower(.38F, .075F, .28F, .098F, .035F),
        lower(.62F, .10F, .53F, .14F, .05F)}};
    table[index_of(Species::shallow_hunter)] = {.fin_count = 5, .fins = {dorsal(.38F, -.13F, .28F, -.18F, .07F),
        dorsal(.58F, -.15F, .55F, -.25F, .09F), pectoral(.64F, .06F, .48F, .10F, .07F),
        lower(.37F, .13F, .26F, .20F, .06F), lower(.60F, .19F, .49F, .27F, .06F)},
        .has_jaw = true, .jaw = {.80F, .105F, 1.0F, .10F, 0.F, .42F, .012F, .10F}};
    table[index_of(Species::jellyfish)].upright = UprightKind::jelly;
    // The squid is a torpedo body with a rear fin and two feeding tentacles; its beak is not visible, so no jaw.
    table[index_of(Species::squid)] = {.amplitude = .6F, .fin_count = 6,
        .fins = {fin(.17F, .0F, .02F, .0F, .11F, .18F, 1.0F), fin(.66F, -.11F, 1.0F, -.115F, .07F, .10F, .8F),
                 fin(.66F, .12F, 1.0F, .105F, .07F, .10F, .8F), fin(.68F, -.05F, .86F, -.075F, .05F, .08F, 1.3F),
                 fin(.68F, .01F, .88F, .02F, .035F, .08F, 1.5F), fin(.68F, .07F, .85F, .10F, .05F, .08F, 1.3F)}};
    table[index_of(Species::barracuda)] = {.tail_start = .9F, .amplitude = .8F, .fin_count = 5,
        .fins = {dorsal(.37F, -.07F, .31F, -.135F, .05F), dorsal(.62F, -.075F, .55F, -.16F, .07F),
                 fin(.69F, .045F, .58F, .035F, .03F, .14F, 1.15F), lower(.37F, .075F, .28F, .135F, .05F),
                 lower(.62F, .10F, .53F, .145F, .04F)},
        .has_jaw = true, .jaw = {.80F, .056F, 1.0F, .05F, 0.F, .30F, .008F, .045F}};
    // The art shows the mouth nearly closed, so the idle jaw angle is 0. The lure stalk sways gently.
    table[index_of(Species::angler)] = {.fin_count = 3, .fins = {dorsal(.40F, -.13F, .29F, -.24F, .12F),
        pectoral(.50F, .01F, .37F, .045F, .05F), lower(.45F, .20F, .33F, .245F, .06F)},
        .has_jaw = true, .jaw = {.60F, .09F, .90F, .083F, 0.F, .38F, .012F, .12F},
        .has_lure = true, .lure = {.70F, -.17F, -.172F, .745F, .14F, .955F, -.098F}};
    // The gulper has no fins; its long whip tail gets a larger, earlier wave. The art shows the mouth closed,
    // so the idle angle is 0 and the lower jaw (the big pouch) swings down to gape.
    table[index_of(Species::gulper)] = {.tail_start = .72F, .amplitude = 1.5F, .fin_count = 0, .fins = {},
        .has_jaw = true, .jaw = {.675F, .018F, 1.0F, .003F, 0.F, .50F, .014F, .20F}};
    // Octopus arms curl and ripple, the head stays rigid (see CreatureRig::deform).
    table[index_of(Species::octopus)].upright = UprightKind::octopus;
    // The leviathan art is drawn with the jaws already apart: rest is the open art, a swing of the lower jaw
    // only widens the gape. Upper and lower teeth interleave, hence the wide soft band at the mouth line.
    table[index_of(Species::leviathan)] = {.fin_count = 6, .fins = {dorsal(.27F, -.05F, .21F, -.16F, .07F),
        dorsal(.43F, -.09F, .36F, -.23F, .08F), dorsal(.62F, -.13F, .52F, -.29F, .10F),
        pectoral(.62F, .04F, .50F, .10F, .07F), lower(.36F, .115F, .26F, .19F, .06F),
        lower(.58F, .22F, .47F, .29F, .06F)},
        .has_jaw = true, .jaw = {.75F, .125F, 1.0F, .09F, 0.F, .40F, .02F, .11F, .18F}};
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

    if (spec.has_lure) {
        // Slow, slightly irregular sway so the bait never looks mechanical.
        lure_angle_ = spec.lure.amplitude * (std::sin(phase * .6F + 1.1F) + .35F * std::sin(phase * 1.7F)) / 1.35F;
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

Vector2 CreatureRig::deform(Vector2 p, int jaw_side) const {
    if (upright_) {
        switch (spec_->upright) {
        case UprightKind::jelly: {
            // Sprite space: the bell ends near y = -0.36, tentacles hang from there down to y = 0.86.
            constexpr float rim = -.36F;
            const float pulse = std::sin(upright_phase_ * .5F);
            const float bell = 1 - smoothstep(-.42F, -.33F, p.y);
            // Tentacle depth below the rim, 0 at the rim to 1 at the tips; lags the bell pulse and ripples
            // with a per-tentacle phase taken from the horizontal position.
            const float t = std::clamp((p.y - rim) / .5F, 0.0F, 1.0F);
            const float ripple = std::sin(upright_phase_ * .8F - 5.5F * t + (p.x - .5F) * 6.0F);
            const float sway = .07F * t * std::sqrt(t) * ripple;
            // The bell contracts (narrower, taller) and relaxes; the rim stays put so tentacles stay attached.
            p.x = .5F + (p.x - .5F) * (1 + .045F * pulse * bell) + sway;
            p.y += (p.y - rim) * -.06F * pulse * bell;
            return p;
        }
        case UprightKind::octopus: {
            // Arms spread out from the roots under the head; the head is a rigid ellipse centred near (.48, -.30).
            const float dx = p.x - .5F, dy = p.y + .08F;
            const float r = std::hypot(dx, dy);
            const float head = smoothstep(.27F, .38F, std::hypot(p.x - .48F, p.y + .30F));
            const float arm = smoothstep(.18F, .45F, r) * head;
            if (arm > 0 && r > 1e-4F) {
                // A wave runs outward along each arm; the angle term gives neighbouring arms different phases.
                const float angle = std::atan2(dy, dx);
                const float phase = upright_phase_ * .45F + 7.0F * r - 2.0F * angle;
                const float side = std::sin(phase) * .035F * arm, curl = std::cos(phase) * .02F * arm;
                p.x += (-dy * side + dx * curl) / r;
                p.y += (dx * side + dy * curl) / r;
            }
            p.y += (p.y + .08F) * .012F * std::sin(upright_phase_ * .3F) * head;  // head breathes slightly
            return p;
        }
        case UprightKind::generic:
            break;
        }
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
        const float band = jaw_side < 0 ? 0.0F : jaw_side > 0 ? 1.0F : smoothstep(-jaw.softness * .25F, jaw.softness, below);
        const float weight = band * smoothstep(-.03F, .35F * length, along) *
                             (1 - smoothstep(.55F * jaw.depth, jaw.depth, std::max(below, 0.0F)));
        if (weight > 0) {
            const float c = weight >= 1 ? jaw_cos_ : std::cos(jaw_angle_ * weight);
            const float s = weight >= 1 ? jaw_sin_ : std::sin(jaw_angle_ * weight);
            x = jaw.hx + c * qx - s * qy;
            y = jaw.hy + s * qx + c * qy;
        }
    }

    // Angler lure: stalk and bulb (everything above the sloping head line) swing about the stalk root.
    if (spec.has_lure) {
        const auto& lure = spec.lure;
        const float above = lure.line_y + (base_x - lure.px) * lure.slope - p.y;
        const float weight = smoothstep(0.0F, .03F, above) * smoothstep(lure.px - .01F, lure.px + .02F, base_x);
        if (weight > 0) {
            const float angle = lure_angle_ * weight;
            const float qx = x - lure.px, qy = y - lure.py;
            x -= qy * angle;
            y += qx * angle;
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

    return body_motion(x, y, base_x);
}

Vector2 CreatureRig::body_motion(float x, float y, float base_x) const {
    // Lunge squash and stretch along the body about the pivot.
    x = spec_->pivot + (x - spec_->pivot) * stretch_;
    y *= squash_y_;

    // Swim wave: linear lookup of the precomputed samples along the body.
    const float position = std::clamp(base_x, 0.0F, 1.0F) * (wave_samples - 1);
    const int low = std::min(static_cast<int>(position), wave_samples - 2);
    y += lerp(wave_[static_cast<std::size_t>(low)], wave_[static_cast<std::size_t>(low) + 1],
              position - static_cast<float>(low));
    return {x, y};
}

std::optional<CreatureRig::Mouth> CreatureRig::mouth() const {
    if (upright_ || !spec_->has_jaw) return std::nullopt;
    const auto& jaw = spec_->jaw;
    const float open = jaw_angle_ - jaw.closed;
    if (open < .02F && jaw.rest_gap <= 0) return std::nullopt;
    const float rest = jaw.closed - jaw.rest_gap;  // angle at which the visible gap starts (upper lip line)
    Mouth m;
    m.openness = std::clamp((jaw_angle_ - rest) / std::max(.05F, jaw.open - rest), 0.0F, 1.0F);
    if (jaw_angle_ - rest < .03F) return std::nullopt;
    const float dx = jaw.mx - jaw.hx, dy = jaw.my - jaw.hy;
    // Fan from the hinge across the arc swept between the upper lip line and the lower jaw line.
    for (int i = 0; i < Mouth::count; ++i) {
        const float a = rest + (jaw_angle_ - rest) * static_cast<float>(i) / (Mouth::count - 1);
        const float c = std::cos(a), s = std::sin(a);
        const float px = jaw.hx + c * dx - s * dy, py = jaw.hy + s * dx + c * dy;
        m.points[static_cast<std::size_t>(i)] = body_motion(px, py, px);
    }
    m.hinge = body_motion(jaw.hx, jaw.hy, jaw.hx);
    return m;
}

CreatureRig::Regions CreatureRig::regions(Species species) {
    const auto& spec = specs[index_of(species)];
    Regions result;
    if (spec.upright != UprightKind::generic) return result;
    for (int i = 0; i < spec.fin_count; ++i) {
        const auto& fin = spec.fins[static_cast<std::size_t>(i)];
        result.fins.push_back({fin.ax, fin.ay, fin.tx, fin.ty, fin.half_width});
    }
    if (spec.has_jaw) result.mouth_line = {spec.jaw.hx, spec.jaw.hy, spec.jaw.mx, spec.jaw.my};
    if (spec.has_lure) {
        result.lure_pivot = Vector2{spec.lure.px, spec.lure.py};
        result.lure_bulb = Vector2{spec.lure.bulb_x, spec.lure.bulb_y};
    }
    return result;
}

std::optional<Vector2> CreatureRig::lure_bulb() const {
    if (upright_ || !spec_->has_lure) return std::nullopt;
    const auto& lure = spec_->lure;
    const float qx = lure.bulb_x - lure.px, qy = lure.bulb_y - lure.py;
    const float x = lure.bulb_x - qy * lure_angle_, y = lure.bulb_y + qx * lure_angle_;
    return body_motion(x, y, lure.bulb_x);
}

}  // namespace abyss
