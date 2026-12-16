/**
 * @file creature_rig.hpp
 * @brief Procedural "rig-lite" animation for traced vector creatures.
 *
 * The traced sprites are flat triangle meshes in normalized sprite space (x 0..1
 * from tail to nose, y centred and measured in sprite widths). A CreatureRig
 * displaces those vertices with smooth soft weights taken from a per-species
 * data table (fin capsules, jaw hinge, tail start) so that fish swim with a
 * travelling body wave, flapping fins, snapping jaws and lunge squash and
 * stretch. It is presentation only: it reads an Agent but never writes
 * simulation state, and its output depends only on (Agent, time), so the same
 * inputs always give the same pose.
 */

#pragma once

#include "abyss/simulation.hpp"

#include <raylib.h>

#include <array>
#include <optional>
#include <vector>

namespace abyss {

struct RigSpec;

/**
 * @brief Per-creature, per-frame deformation of normalized sprite coordinates.
 *
 * Construct once per creature draw (this evaluates the swim phase, attack
 * pose and fin phases) and then call deform() for every vertex. Cheap enough
 * for thousands of vertices per frame: the travelling wave is sampled from a
 * small lookup table and fins/jaw only touch vertices inside their regions.
 */
class CreatureRig {
public:
    /**
     * @brief Evaluate the pose of one creature.
     * @param fish    Agent providing id, species, velocity, facing and attack state.
     * @param time    Session seconds driving all cyclic motion.
     * @param upright True for bell/tentacle forms that stay vertical (jellyfish, octopus); they use a bell
     *                pulse with trailing tentacles (jellyfish) or a curling arm wave (octopus).
     * @param width   Body units covered by the sprite width (converts sprite y to body units).
     */
    CreatureRig(const Agent& fish, float time, bool upright, float width);

    /**
     * @brief Displace one normalized sprite vertex.
     * @param p Rest-pose normalized sprite coordinate (x tail 0 to nose 1, y in sprite widths).
     * @param jaw_side 0 blends the lower jaw in over a soft band below the mouth line (vector art);
     *        -1 keeps the vertex with the upper jaw; +1 moves it rigidly with the lower jaw. Textured
     *        meshes split their cells along the mouth line, so the jaw opens without stretching the image.
     * @return Deformed coordinate in the same space.
     */
    [[nodiscard]] Vector2 deform(Vector2 p, int jaw_side = 0) const;

    /**
     * @brief Jaw opening currently applied, as a rotation of the lower jaw in radians (0 = art rest pose).
     * @return Jaw rotation in radians.
     */
    [[nodiscard]] float jaw_angle() const noexcept { return jaw_angle_; }
    /**
     * @brief Length stretch factor currently applied along the body (1 = rest, <1 squash, >1 stretch).
     * @return Stretch factor along the body.
     */
    [[nodiscard]] float stretch() const noexcept { return stretch_; }

    /// Wedge between the lips swept by the lower jaw, in deformed normalized sprite coordinates.
    struct Mouth {
        static constexpr int count = 4;       ///< Arc samples (a fan of count - 1 triangles around the hinge).
        Vector2 hinge{};                      ///< Jaw hinge.
        std::array<Vector2, count> points{};  ///< Mouth-line tip rotated from the upper lip to the lower jaw.
        float openness = 0;                   ///< Gape in [0, 1] (0 closed, 1 full).
    };
    /**
     * @brief Dark mouth-interior wedge for the current pose.
     * @return The wedge, or nothing for jawless species, upright forms and a closed mouth.
     */
    [[nodiscard]] std::optional<Mouth> mouth() const;
    /**
     * @brief Position of the angler lure bulb after the stalk sway.
     * @return Bulb centre in deformed normalized sprite coordinates, or nothing for other species.
     */
    [[nodiscard]] std::optional<Vector2> lure_bulb() const;

    /// The measured regions of one species in normalized sprite coordinates, for mesh layout and alignment checks.
    struct Regions {
        /// Free fin, tentacle or leg: a capsule from its base to its tip.
        struct Capsule {
            float ax;     ///< Base x.
            float ay;     ///< Base y.
            float tx;     ///< Tip x.
            float ty;     ///< Tip y.
            float radius; ///< Capsule radius.
        };
        std::vector<Capsule> fins;                                   ///< Free capsule regions of the species.
        std::optional<std::array<float, 4>> mouth_line;              ///< Jaw hinge (x, y) then mouth tip (x, y).
        std::optional<Vector2> lure_pivot;                           ///< Angler stalk root.
        std::optional<Vector2> lure_bulb;                            ///< Angler lure bulb at rest.
    };
    /**
     * @brief Rig data of a species.
     * @param species Species to look up.
     * @return Its regions (empty for species without a rig entry or for upright forms).
     */
    [[nodiscard]] static Regions regions(Species species);

    /** @brief Number of samples of the travelling wave lookup table (including both ends). */
    static constexpr int wave_samples = 17;
    /** @brief Maximum number of free capsule regions (fins, antennae, tentacles, legs) a species entry may declare. */
    static constexpr int max_fins = 8;

private:
    /// Lunge squash/stretch and swim wave applied to an already jaw/lure/fin displaced point.
    [[nodiscard]] Vector2 body_motion(float x, float y, float base_x) const;
    struct FinFrame {
        float sin_phase = 0, cos_phase = 1;  ///< Flap phase of this fin.
        float amplitude = 0;                  ///< Tip displacement in sprite units.
    };

    const RigSpec* spec_ = nullptr;  ///< Species data entry (defined in creature_rig.cpp).
    bool upright_ = false;
    float width_ = 1;
    float upright_phase_ = 0;     ///< Bell breathing and tentacle sway phase.
    float stretch_ = 1, squash_y_ = 1, pivot_x_ = .5F;
    float jaw_angle_ = 0, jaw_cos_ = 1, jaw_sin_ = 0;
    float lure_angle_ = 0;        ///< Swing angle of the angler lure stalk in radians.
    float tail_start_ = .85F;
    float turn_bend_ = 0;         ///< Sprite-y tail offset caused by turning.
    std::array<float, wave_samples> wave_{};
    std::array<FinFrame, max_fins> fins_{};
};

}  // namespace abyss
