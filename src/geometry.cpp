#include "abyss/geometry.hpp"
#include "abyss/portable_math.hpp"

#include <algorithm>

namespace abyss {
namespace {

double dot(Vec2 a, Vec2 b) noexcept {
    return static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y;
}

double cross(Vec2 a, Vec2 b) noexcept {
    return static_cast<double>(a.x) * b.y - static_cast<double>(a.y) * b.x;
}

double point_segment(Vec2 point, Vec2 start, Vec2 end) noexcept {
    const Vec2 axis = end - start;
    const double length = length_squared(axis);
    if (length == 0.0) {
        return length_squared(point - start);
    }
    const auto t = static_cast<float>(std::clamp(dot(point - start, axis) / length, 0.0, 1.0));
    return length_squared(point - (start + axis * t));
}

double segment_distance(Vec2 a, Vec2 b, Vec2 c, Vec2 d) noexcept {
    const Vec2 ab = b - a;
    const Vec2 cd = d - c;
    const double determinant = cross(ab, cd);
    if (determinant != 0.0) {
        const double t = cross(c - a, cd) / determinant;
        const double u = cross(c - a, ab) / determinant;
        if (t >= 0.0 && t <= 1.0 && u >= 0.0 && u <= 1.0) {
            return 0.0;
        }
    }
    return std::min({point_segment(a, c, d), point_segment(b, c, d),
                     point_segment(c, a, b), point_segment(d, a, b)});
}

Vec2 unit_facing(Vec2 facing) noexcept {
    const Vec2 unit = normalized(facing);
    return unit == Vec2{} ? Vec2{1.0F, 0.0F} : unit;
}

Vec2 turn(Vec2 from, double radians) noexcept {
    if (radians == 0) return from;
    const auto rotation = portable_math::sin_cos(radians);
    const auto sine = static_cast<float>(rotation.sin);
    const auto cosine = static_cast<float>(rotation.cos);
    return {from.x * cosine - from.y * sine, from.x * sine + from.y * cosine};
}

}  // namespace

FishGeometry fish_geometry(Pose pose) noexcept {
    const Vec2 facing = unit_facing(pose.facing);
    return {
        pose.position - facing * (0.38F * pose.size),
        pose.position + facing * (body_front_fraction * pose.size),
        pose.position + facing * (1.02F * pose.size),
        body_radius_fraction * pose.size,
        0.23F * pose.size,
    };
}

double body_distance_squared(Vec2 point, const FishGeometry& body) noexcept {
    return point_segment(point, body.back, body.front);
}

bool mouth_overlaps(Pose attacker, Pose victim) noexcept {
    attacker.position = attacker.position - victim.position;
    victim.position = {};
    const auto mouth = fish_geometry(attacker);
    const auto body = fish_geometry(victim);
    const double radius = mouth.mouth_radius + body.body_radius;
    return body_distance_squared(mouth.mouth, body) <= radius * radius;
}

bool mouth_contact(Pose from, Pose to, Pose prey_from, Pose prey_to) noexcept {
    const float reach = 1.25F * from.size + 1.15F * prey_from.size;
    const Vec2 start = from.position - prey_from.position;
    const Vec2 end = to.position - prey_to.position;
    if (point_segment({}, start, end) > static_cast<double>(reach) * reach) {
        return false;
    }

    const Vec2 initial_facing = unit_facing(from.facing);
    const Vec2 final_facing = unit_facing(to.facing);
    const Vec2 initial_prey_facing = unit_facing(prey_from.facing);
    const Vec2 final_prey_facing = unit_facing(prey_to.facing);
    const double attacker_turn = portable_math::atan2(cross(initial_facing, final_facing),
                                                       dot(initial_facing, final_facing));
    const double prey_turn = portable_math::atan2(cross(initial_prey_facing, final_prey_facing),
                                                   dot(initial_prey_facing, final_prey_facing));
    const int slices = initial_facing == final_facing && initial_prey_facing == final_prey_facing ? 1 : 8;
    Vec2 mouth = fish_geometry({start, initial_facing, from.size}).mouth;
    for (int slice = 0; slice < slices; ++slice) {
        const float upper = static_cast<float>(slice + 1) / slices;
        const float mid = upper - 0.5F / slices;
        const auto body = fish_geometry({{}, turn(initial_prey_facing, prey_turn * mid),
                                         prey_from.size});
        const auto next_mouth = fish_geometry({start + (end - start) * upper,
            turn(initial_facing, attacker_turn * upper), from.size});
        const double radius = body.body_radius + next_mouth.mouth_radius;
        if (segment_distance(mouth, next_mouth.mouth, body.back, body.front) <= radius * radius) {
            return true;
        }
        mouth = next_mouth.mouth;
    }
    // Midpoint orientations approximate the interior only; test the actual end poses.
    return slices != 1 && (mouth_overlaps(from, prey_from) || mouth_overlaps(to, prey_to));
}

}  // namespace abyss
