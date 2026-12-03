#include "landmarks.hpp"

#include <algorithm>
#include <cmath>

namespace abyss {
namespace {

constexpr std::array tints{Color{101, 199, 183, 255}, Color{85, 179, 155, 255}, Color{182, 144, 244, 255}};
constexpr std::array names{"CORAL REEF", "KELP FOREST", "THERMAL VENTS"};

void shelf(Vector2 p, float width, Color color) {
    DrawTriangle({p.x - width, p.y}, {p.x + width, p.y}, {p.x - width * .30F, p.y - 57}, color);
    DrawTriangle({p.x - width * .37F, p.y}, {p.x + width, p.y}, {p.x + width * .26F, p.y - 40}, color);
    DrawTriangle({p.x - width, p.y}, {p.x + width * .1F, p.y + 42}, {p.x + width, p.y}, color);
}

void coral(Vector2 p, float time, Color tint) {
    shelf({p.x, p.y + 121}, 239, Color{13, 47, 66, 255});
    for (int i = 0; i < 9; ++i) {
        const float x = p.x - 168 + i * 42;
        const float baseline = p.y + 104 - (i * 11 % 32);
        const float height = 96 + (i * 47 % 126);
        const float sway = 5 * std::sin(time * .6F + i * .66F);
        const auto paint = ColorLerp(tint, Color{197, 123, 167, 255}, .20F * (i % 4));
        const Vector2 fork{x + 12 + sway, baseline - height * .52F};
        DrawLineEx({x, baseline}, fork, 10, Fade(paint, .44F));
        DrawLineEx(fork, {x + sway + 19, baseline - height}, 6, Fade(paint, .60F));
        DrawLineEx(fork, {x - 17, fork.y - 21}, 5, Fade(paint, .44F));
        DrawLineEx({x - 17, fork.y - 21}, {x - 27 + sway, fork.y - 60}, 3, Fade(paint, .59F));
        DrawLineEx({x + 16 + sway, fork.y - 22}, {x + 47, fork.y - 59}, 4, Fade(paint, .46F));
        DrawCircleV({x + sway + 19, baseline - height}, 4, Fade(paint, .66F));
        for (int j = 0; j < 3; ++j) {
            const float t = .27F + j * .22F;
            const Vector2 inlet{fork.x + (7 + sway * .5F) * t, fork.y - height * .39F * t};
            DrawLineEx(inlet, {inlet.x - 9 - 10 * t, inlet.y - 17 - j * 4}, 2.8F, Fade(paint, .56F));
            DrawLineEx(inlet, {inlet.x + 15 + 7 * t, inlet.y - 13 - j * 4}, 2.8F, Fade(paint, .58F));
        }
    }
}

void kelp(Vector2 p, float time, Color tint) {
    shelf({p.x, p.y + 142}, 235, Color{8, 27, 49, 255});
    for (int i = 0; i < 9; ++i) {
        const float x = p.x - 172 + i * 42;
        const float height = 151 + (i * 61 % 128);
        Vector2 last{x, p.y + 135 - (i % 3) * 12.0F};
        for (int j = 1; j <= 6; ++j) {
            const float t = j / 6.0F;
            const auto base_y = p.y + 135 - (i % 3) * 12.0F;
            const Vector2 next{x + std::sin(time * .58F + i * .53F + t * 4) * t * 32, base_y - height * t};
            DrawLineEx(last, next, 6 - 3 * t, Fade(tint, .43F));
            const float spread = (j % 2 == 0 ? -1.0F : 1.0F) * (28 - 13 * t);
            const Vector2 tip{next.x + spread, next.y - 23};
            const Vector2 root{next.x, next.y + 12};
            const Vector2 blade{tip.x + spread * .06F, tip.y + 14 - i % 5};
            const auto leaf = Fade(ColorLerp(tint, interface_violet, .12F * (i % 3)), .37F);
            if (spread > 0) DrawTriangle(root, blade, tip, leaf);
            else DrawTriangle(root, tip, blade, leaf);
            DrawLineEx(root, tip, 2.9F - t, Fade(tint, .55F));
            last = next;
        }
    }
}

void vents(Vector2 p, float time, Color tint) {
    shelf({p.x, p.y + 134}, 231, Color{17, 18, 42, 255});
    for (int i = 0; i < 5; ++i) {
        const float x = p.x - 149 + i * 69;
        const float y = p.y + 99 - (i * 19 % 92);
        DrawLineEx({x - 8, p.y + 122}, {x, y}, 26, Color{31, 32, 66, 255});
        DrawLineEx({x + 4, p.y + 119}, {x + 7, y + 8}, 5, Color{58, 49, 97, 255});
        DrawCircleGradient(static_cast<int>(x), static_cast<int>(y), 34, Fade(tint, .52F), Fade(tint, 0));
        DrawLineEx({x - 9, y}, {x + 10, y}, 4, tint);
        for (int j = 0; j < 10; ++j) {
            const float life = std::fmod(time * .36F + j * .11F + i * .28F, 1.0F);
            const Vector2 bubble{x + 26 * life * std::sin(life * 5.0F + i), y - 170 * life};
            DrawCircleSector(bubble, 2.7F + life * 2.8F, 0, 360, 10, Fade(tint, .52F * (1 - life)));
        }
    }
}

}  // namespace

void draw_landmarks(const World& world, Rectangle view, float time) {
    for (const auto& site : world.hotspots) {
        const Vector2 center{site.center.x, site.center.y};
        if (!CheckCollisionCircleRec(center, 330, view)) continue;
        const auto tint = tints[static_cast<std::size_t>(site.zone)];
        DrawCircleGradient(static_cast<int>(center.x), static_cast<int>(center.y), 323,
                           Fade(tint, site.zone == Zone::midnight ? .15F : .12F), Fade(tint, 0));
        switch (site.zone) {
        case Zone::sunlight: coral(center, time, tint); break;
        case Zone::twilight: kelp(center, time, tint); break;
        case Zone::midnight: vents(center, time, tint); break;
        }
    }
}

void draw_landmark_marker(const UiFont& font, const World& world, Vec2 school, Camera2D camera,
                          Rectangle view, Rectangle hud) {
    const Hotspot* nearest = nullptr;
    double best = 1350.0 * 1350.0;
    for (const auto& site : world.hotspots) {
        if (CheckCollisionPointRec({site.center.x, site.center.y}, view)) continue;
        const auto gap = length_squared(site.center - school);
        if (gap < best) {
            nearest = &site;
            best = gap;
        }
    }
    if (!nearest) return;
    const auto p = GetWorldToScreen2D({nearest->center.x, nearest->center.y}, camera);
    const float dx = p.x - canvas_width / 2.0F, dy = p.y - canvas_height / 2.0F;
    const float horizontal = (canvas_width / 2.0F - 26) / std::max(1.0F, std::abs(dx));
    const float vertical = (canvas_height / 2.0F - 34) / std::max(1.0F, std::abs(dy));
    const float edge = std::min(horizontal, vertical);
    Vector2 pin{canvas_width / 2.0F + dx * edge, canvas_height / 2.0F + dy * edge};
    const float angle = std::atan2(dy, dx);
    const auto place = [&](float forward, float across) {
        return Vector2{pin.x + std::cos(angle) * forward - std::sin(angle) * across,
                       pin.y + std::sin(angle) * forward + std::cos(angle) * across};
    };
    const auto kind = static_cast<std::size_t>(nearest->zone);
    const auto tint = ColorLerp(tints[kind], interface_text, .43F);
    const auto* label = names[kind];
    const auto w = font.width(label, 11, .75F);
    const auto text_at = [&] {
        const auto near = place(-66, 15);
        return Rectangle{std::clamp(near.x - w / 2, 9.0F, canvas_width - 9 - w),
                         std::clamp(near.y - 6, 9.0F, canvas_height - 20.0F), w, 13};
    };
    if (CheckCollisionCircleRec(pin, 21, hud) || CheckCollisionRecs(text_at(), hud)) {
        if (horizontal < vertical) pin.y = hud.y + hud.height + 75;
        else pin.x = hud.x + hud.width + 88;
    }
    DrawCircleGradient(static_cast<int>(pin.x), static_cast<int>(pin.y), 24, Fade(tint, .37F), Fade(tint, 0));
    DrawLineEx(place(7, 0), place(-4, -6), 1.7F, tint);
    DrawLineEx(place(7, 0), place(-4, 6), 1.7F, tint);
    const auto where = text_at();
    font.text(label, where.x, where.y, 11, tint, .75F);
}

}  // namespace abyss
