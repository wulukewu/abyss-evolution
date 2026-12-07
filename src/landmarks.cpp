#include "landmarks.hpp"

#include "prop_art.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace abyss {
namespace {

constexpr std::array tints{Color{101, 199, 183, 255}, Color{85, 179, 155, 255}, Color{182, 144, 244, 255}};
constexpr std::array names{"CORAL REEF", "KELP FOREST", "THERMAL VENTS"};

void shelf(Vector2 p, float width, Color color) {
    DrawTriangle({p.x - width, p.y}, {p.x + width, p.y}, {p.x - width * .30F, p.y - 57}, color);
    DrawTriangle({p.x - width * .37F, p.y}, {p.x + width, p.y}, {p.x + width * .26F, p.y - 40}, color);
    DrawTriangle({p.x - width, p.y}, {p.x + width * .1F, p.y + 42}, {p.x + width, p.y}, color);
}

void rock(Vector2 center, float width, float height, int variation, Color stone, Color crest) {
    constexpr int sides = 9;
    std::array<Vector2, sides + 2> mesh{};
    mesh[0] = center;
    for (int i = 0; i < sides; ++i) {
        const float angle = -(i + .25F) * 2.0F * PI / sides;
        const float edge = .80F + .048F * ((i * 19 + variation * 11 + i * variation * 3) % 10);
        mesh[i + 1] = {center.x + width * edge * std::cos(angle), center.y + height * edge * std::sin(angle)};
    }
    mesh.back() = mesh[1];
    DrawTriangleFan(mesh.data(), mesh.size(), stone);
    for (int i = 1; i <= 3; ++i) {
        DrawTriangle(center, mesh[i + 1], mesh[i + 2], ColorLerp(stone, crest, .52F + i * .08F));
    }
}

void rock_bed(Vector2 p, Color stone, Color crest) {
    for (int i = 0; i < 8; ++i) {
        const float x = p.x - 172 + i * 48;
        const float y = p.y - (i * 13 % 29);
        rock({x, y}, 30 + (i * 11 % 24), 19 + (i * 13 % 27), i, stone, crest);
    }
    for (int i = 0; i < 9; ++i) {
        const float extent = i < 5 ? -1.0F : 1.0F;
        const float x = p.x - 203 + i * 51;
        const float y = p.y + 15 + i * 7 % 14;
        rock({x, y}, 13 + (i * 7 % 20), 7 + (i * 7 % 11), i + 9,
             ColorLerp(stone, crest, .17F), crest);
        if (i == 0 || i == 8) rock({x + extent * 22, y + 12}, 8, 5, i + 16, crest, crest);
    }
}

void round_branch(Vector2 from, Vector2 elbow, Vector2 tip, float width, Color color) {
    DrawLineEx(from, elbow, width, color);
    DrawCircleSector(elbow, width * .50F, 0, 360, 12, color);
    DrawLineEx(elbow, tip, width * .77F, color);
    DrawCircleSector(tip, width * .385F, 0, 360, 12, color);
}

// Traced scenery placement around a hotspot centre (bottom-centre bases, world units).
constexpr float vent_width = 300;
constexpr std::array<Vector2, 3> vent_mouth_fractions{{{.525F, .816F}, {.253F, .518F}, {.778F, .366F}}};

/// Chimney mouths of a vent site: from the traced prop when present, else the procedural layout.
std::vector<Vector2> vent_mouths(Vector2 p) {
    std::vector<Vector2> mouths;
    if (prop_art().has(Prop::vent)) {
        for (const auto f : vent_mouth_fractions) {
            mouths.push_back({p.x + (f.x - .5F) * vent_width, p.y + 150 - f.y * vent_width});
        }
    } else {
        for (int i = 0; i < 5; ++i) mouths.push_back({p.x - 149 + i * 69.0F, p.y + 99 - (i * 19 % 92)});
    }
    return mouths;
}

bool traced_coral(Vector2 p, float time) {
    const auto& art = prop_art();
    if (!art.has(Prop::coral_a) || !art.has(Prop::coral_b)) return false;
    PropStyle style;
    style.time = time;
    style.sway = 3;
    // The traced coral is louder than the fish; pull it toward the reef rock (ART_DIRECTION section 3).
    style.tint = {44, 92, 104, 255};
    style.tint_amount = .30F;
    art.draw(Prop::coral_b, {p.x - 92, p.y + 142}, 250, style);
    style.mirror = true;
    art.draw(Prop::coral_a, {p.x + 98, p.y + 144}, 230, style);
    style.mirror = false;
    art.draw(Prop::coral_a, {p.x - 4, p.y + 156}, 150, style);
    return true;
}

bool traced_kelp(Vector2 p, float time, Color tint) {
    const auto& art = prop_art();
    if (!art.has(Prop::kelp)) return false;
    PropStyle style;
    style.time = time;
    style.tint = tint;
    style.tint_amount = .12F;
    for (int i = 0; i < 6; ++i) {
        const float height = 170 + (i * 61 % 120);
        style.sway = 14 + 4 * (i % 3);
        style.mirror = i % 2 == 1;
        art.draw(Prop::kelp, {p.x - 175 + i * 70.0F + (i * 37 % 19), p.y + 150 - (i % 3) * 8.0F},
                 height / art.aspect(Prop::kelp), style);
    }
    return true;
}

void coral(Vector2 p, float time) {
    if (traced_coral(p, time)) return;
    constexpr Color stone{19, 57, 76, 255}, crest{35, 88, 100, 255};
    constexpr std::array corals{Color{201, 123, 145, 255}, Color{222, 156, 112, 255}, Color{167, 120, 190, 255}};
    rock_bed({p.x, p.y + 118}, stone, crest);
    for (int i = 0; i < 8; ++i) {
        const float x = p.x - 154 + i * 43;
        const float root = p.y + 102 - (i * 11 % 24);
        const float height = 55 + (i * 37 % 80);
        const float lean = 9.0F * std::sin(.70F * time + i * .75F);
        const auto paint = ColorLerp(corals[(i * 2 + 1) % corals.size()], crest, .23F);
        const Vector2 base{x, root};
        const Vector2 crown{x + lean * .56F, root - height * .59F};
        round_branch(base, crown, {x + lean + 3, root - height}, 12, paint);
        for (const float side : {-1.0F, 1.0F}) {
            const float span = (22 + (i * 7 % 13)) * side;
            const Vector2 fork{x + span * .66F + lean * .54F, root - height * .48F};
            round_branch({x + lean * .18F, root - height * .27F}, fork,
                         {x + span + lean * .90F, root - height * .82F}, 9, paint);
            round_branch(crown, {crown.x + span * .39F, crown.y - height * .14F},
                         {x + span * .53F + lean, root - height * .93F}, 7,
                         ColorLerp(paint, interface_text, .08F));
            round_branch(fork, {fork.x + span * .35F, fork.y - 5},
                         {fork.x + span * .46F, fork.y - 17}, 5.3F, paint);
        }
    }
}

void kelp(Vector2 p, float time, Color tint) {
    if (traced_kelp(p, time, tint)) return;
    rock_bed({p.x, p.y + 146}, Color{9, 28, 47, 255}, Color{21, 53, 65, 255});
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
    if (prop_art().has(Prop::vent)) {
        prop_art().draw(Prop::vent, {p.x, p.y + 150}, vent_width, {});
        int i = 0;
        for (const auto mouth : vent_mouths(p)) {
            // Drifting smoke over the traced plume, plus glowing mouths and bubbles.
            for (int j = 0; j < 5; ++j) {
                const float life = std::fmod(time * .11F + j / 5.0F + i * .37F, 1.0F);
                const Vector2 puff{mouth.x + 26 * life * std::sin(life * 3.1F + i), mouth.y - 10 - 200 * life};
                const auto smoke = ColorLerp(Color{70, 78, 90, 255}, Color{22, 28, 40, 255}, life);
                DrawCircleGradient(puff.x, puff.y, 8 + 28 * life, Fade(smoke, .30F * (1 - life) * std::min(1.0F, life * 6)),
                                   Fade(smoke, 0));
            }
            DrawCircleGradient(static_cast<int>(mouth.x), static_cast<int>(mouth.y), 30, Fade(tint, .45F), Fade(tint, 0));
            for (int j = 0; j < 8; ++j) {
                const float life = std::fmod(time * .36F + j * .13F + i * .28F, 1.0F);
                const Vector2 bubble{mouth.x + 22 * life * std::sin(life * 5.0F + i), mouth.y - 160 * life};
                DrawCircleSector(bubble, 2.4F + life * 2.4F, 0, 360, 10, Fade(tint, .45F * (1 - life)));
            }
            ++i;
        }
        return;
    }
    shelf({p.x, p.y + 134}, 231, Color{17, 18, 42, 255});
    for (int i = 0; i < 5; ++i) {
        const float x = p.x - 149 + i * 69;
        const float y = p.y + 99 - (i * 19 % 92);
        DrawLineEx({x - 8, p.y + 122}, {x, y}, 26, Color{31, 32, 66, 255});
        DrawLineEx({x + 4, p.y + 119}, {x + 7, y + 8}, 5, Color{58, 49, 97, 255});
        // Mineral smoke rising from each chimney: soft, drifting, fading as it widens.
        for (int j = 0; j < 9; ++j) {
            const float life = std::fmod(time * .11F + j / 9.0F + i * .37F, 1.0F);
            const Vector2 puff{x + 30 * life * std::sin(life * 3.1F + i) + 18 * life * life, y - 12 - 230 * life};
            const float radius = 9 + 34 * life;
            const auto smoke = ColorLerp(Color{58, 66, 78, 255}, Color{22, 28, 40, 255}, life);
            DrawCircleGradient(puff.x, puff.y, radius, Fade(smoke, .55F * (1 - life) * std::min(1.0F, life * 6)),
                               Fade(smoke, 0));
        }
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
        if (!CheckCollisionCircleRec(center, std::max(330.0F, site.radius), view)) continue;
        const auto tint = tints[static_cast<std::size_t>(site.zone)];
        const float glow = .16F + .84F * site.richness();
        DrawCircleGradient(static_cast<int>(center.x), static_cast<int>(center.y), 323,
                           Fade(tint, .48F * glow), Fade(tint, 0));
        switch (site.zone) {
        case Zone::sunlight: coral(center, time); break;
        case Zone::twilight: kelp(center, time, tint); break;
        case Zone::midnight: vents(center, time, tint); break;
        }
    }
}

void draw_landmark_glow(const World& world, Rectangle view, float time) {
    for (const auto& site : world.hotspots) {
        if (site.zone != Zone::midnight) continue;
        const Vector2 p{site.center.x, site.center.y};
        if (!CheckCollisionCircleRec(p, 330, view)) continue;
        const auto tint = tints[static_cast<std::size_t>(site.zone)];
        const float glow = .25F + .75F * site.richness();
        const auto mouths = vent_mouths(p);
        for (int i = 0; i < static_cast<int>(mouths.size()); ++i) {
            const float x = mouths[i].x;
            const float y = mouths[i].y;
            DrawCircleGradient(x, y, 26, Fade(tint, .70F * glow), Fade(tint, 0));
            DrawLineEx({x - 9, y}, {x + 10, y}, 4, Fade(tint, glow));
            for (int j = 0; j < 10; ++j) {
                const float life = std::fmod(time * .36F + j * .11F + i * .28F, 1.0F);
                const Vector2 bubble{x + 26 * life * std::sin(life * 5.0F + i), y - 170 * life};
                DrawCircleSector(bubble, 2.0F + life * 2.0F, 0, 360, 8, Fade(tint, .40F * glow * (1 - life)));
            }
        }
    }
}

void draw_landmark_marker(const UiFont& font, const World& world, Vec2 school, Camera2D camera,
                          Rectangle view, Vector2 size, UiZones& zones) {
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
    const Vector2 center{size.x * .5F, size.y * .5F};
    const float dx = p.x - center.x, dy = p.y - center.y;
    const float horizontal = (center.x - 26) / std::max(1.0F, std::abs(dx));
    const float vertical = (center.y - (dy < 0 ? 46 : 34)) / std::max(1.0F, std::abs(dy));
    const float edge = std::min(horizontal, vertical);
    Vector2 pin{center.x + dx * edge, center.y + dy * edge};
    constexpr float reach = 12;
    const auto arrow_box = zones.clear({pin.x - reach, pin.y - reach, 2 * reach, 2 * reach}, size.y);
    pin.y = arrow_box.y + reach;
    zones.add(arrow_box);
    const float angle = std::atan2(dy, dx);
    const auto place = [&](float forward, float across) {
        return Vector2{pin.x + std::cos(angle) * forward - std::sin(angle) * across,
                       pin.y + std::sin(angle) * forward + std::cos(angle) * across};
    };
    const auto kind = static_cast<std::size_t>(nearest->zone);
    const auto tint = Fade(ColorLerp(tints[kind], interface_text, .43F), .36F + .64F * nearest->richness());
    const auto* label = TextFormat("%s %.0f%%", names[kind], nearest->richness() * 100);
    const auto w = font.width(label, ui_type::caption, .75F);
    DrawCircleGradient(static_cast<int>(pin.x), static_cast<int>(pin.y), 24, Fade(tint, .37F), Fade(tint, 0));
    DrawLineEx(place(7, 0), place(-4, -6), 1.7F, tint);
    DrawLineEx(place(7, 0), place(-4, 6), 1.7F, tint);
    const auto near = place(-66, 15);
    const auto text = zones.clear(
        {std::clamp(near.x - w / 2, ui_metrics::margin, size.x - ui_metrics::margin - w),
         std::clamp(near.y - 6, ui_metrics::margin, size.y - ui_metrics::margin - ui_type::caption), w,
         ui_type::caption}, size.y);
    zones.add(text);
    font.text(label, text.x, text.y, ui_type::caption, tint, .75F);
}

}  // namespace abyss
