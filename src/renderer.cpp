#include "renderer.hpp"

#include "creatures.hpp"
#include "landmarks.hpp"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace abyss {
namespace {

constexpr Color sea_light{24, 86, 101, 255};
constexpr Color sea_twilight{18, 39, 72, 255};
constexpr Color sea_midnight{5, 8, 22, 255};
constexpr Color plankton{249, 218, 144, 255};
constexpr Color violet = interface_violet;
constexpr std::array species_tints{
    school_light, prey_light, Color{202, 156, 114, 255}, Color{205, 177, 111, 255},
    Color{229, 142, 135, 255}, Color{103, 209, 220, 255}, Color{208, 164, 245, 255},
    Color{170, 143, 235, 255}, Color{121, 175, 213, 255}, Color{189, 147, 228, 255},
    Color{129, 194, 204, 255}, Color{185, 144, 218, 255}, Color{174, 151, 237, 255},
};
static_assert(species_tints.size() == static_cast<std::size_t>(Species::count));

Vector2 point(Vec2 position) { return {position.x, position.y}; }

Rectangle camera_view(Camera2D camera) {
    const Vector2 corner = GetScreenToWorld2D({0, 0}, camera);
    return {corner.x, corner.y, canvas_width / camera.zoom, canvas_height / camera.zoom};
}

float smooth(float lower, float upper, float value) {
    const auto t = std::clamp((value - lower) / (upper - lower), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

struct WaterLight {
    Vec2 center;
    float darkness;
    float range;

    [[nodiscard]] float visibility(Vec2 position) const {
        if (darkness == 0) return 1;
        const auto distance = static_cast<float>(length_squared(position - center));
        return 1 - darkness * smooth(range * range * .45F, range * range, distance);
    }
};

void draw_light_shafts(float surface, float world_x, float time) {
    constexpr float spacing = 196;
    const float drift = std::fmod(world_x * .27F, spacing);
    const auto vertex = [](float x, float y, unsigned char alpha) {
        rlColor4ub(164, 239, 223, alpha);
        rlVertex2f(x, y);
    };
    rlBegin(RL_TRIANGLES);
    for (int i = -2; i < 7; ++i) {
        const float x = i * spacing - drift + 12 * std::sin(time * .28F + i * .3F);
        const float y = 430 + 54 * (i & 3);
        const float width = 51 + 8 * (i & 3);
        const auto alpha = static_cast<unsigned char>(25 * surface);
        const float end = x + y * .40F;
        vertex(x - width, 0, 0);
        vertex(end - width * 1.3F, y, 0);
        vertex(x, 0, alpha);
        vertex(x, 0, alpha);
        vertex(end - width * 1.3F, y, 0);
        vertex(end, y, 0);
        vertex(x, 0, alpha);
        vertex(end, y, 0);
        vertex(x + width, 0, 0);
        vertex(x + width, 0, 0);
        vertex(end, y, 0);
        vertex(end + width * 1.3F, y, 0);
    }
    rlEnd();
}

void draw_water(const World& world, Rectangle view, Camera2D camera, const WaterLight& light, float time) {
    const auto sample = [&](int y) {
        const float depth = (view.y + y * view.height / canvas_height) / world.size.y;
        auto color = ColorLerp(sea_light, sea_twilight, smooth(.04F, .31F, depth));
        color = ColorLerp(color, Color{14, 20, 47, 255}, smooth(.32F, .58F, depth));
        color = ColorLerp(color, Color{7, 30, 53, 255}, .25F * static_cast<float>(y) / canvas_height);
        return ColorLerp(color, sea_midnight, light.darkness);
    };
    for (int y = 0; y < canvas_height; y += 30) {
        DrawRectangleGradientV(0, y, canvas_width, 30, sample(y), sample(y + 30));
    }
    const float surface = 1 - smooth(0, .32F, light.center.y / world.size.y);
    if (surface > 0) draw_light_shafts(surface, view.x, time);
    if (light.darkness > 0) {
        const auto center = GetWorldToScreen2D(point(light.center), camera);
        constexpr Color halo{53, 123, 138, 255};
        DrawCircleGradient(static_cast<int>(center.x), static_cast<int>(center.y), light.range * camera.zoom,
                           Fade(halo, light.darkness * .54F), Fade(halo, 0));
    }
}

void draw_water_marks(Rectangle view, const WaterLight& light, float time) {
    for (const int spacing : {63, 136}) {
        const float parallax = spacing == 63 ? .55F : .84F;
        const int first_row = static_cast<int>(std::floor(view.y * parallax / spacing)) - 1;
        const int first_col = static_cast<int>(std::floor(view.x * parallax / spacing)) - 1;
        for (int row = first_row; row <= first_row + view.height / spacing + 3; ++row) {
            for (int col = first_col; col <= first_col + view.width / spacing + 3; ++col) {
                const auto hash = static_cast<std::uint32_t>(row) * 73856093u ^
                                  static_cast<std::uint32_t>(col) * 19349663u;
                const Vec2 p{view.x * (1 - parallax) + col * spacing + hash % spacing,
                    view.y * (1 - parallax) + row * spacing + (hash >> 8) % spacing + 6 * std::sin(time + hash % 37)};
                const float amount = light.visibility(p) * (spacing == 63 ? .19F : .27F);
                if (amount < .02F) continue;
                DrawCircleSector(point(p), spacing == 63 ? .90F : 1.45F, 0, 360, 8,
                                 Fade(Color{145, 195, 221, 255}, amount));
            }
        }
    }
}

void draw_boundaries(const World& world, Rectangle view, const WaterLight& light, float time) {
    constexpr Color outside{4, 10, 23, 255};
    const float right = view.x + view.width, bottom = view.y + view.height;
    if (view.x < 0) DrawRectangleRec({view.x, view.y, -view.x, view.height}, outside);
    if (right > world.size.x) DrawRectangleRec({world.size.x, view.y, right - world.size.x, view.height}, outside);
    if (view.y < 0) DrawRectangleRec({view.x, view.y, view.width, -view.y}, outside);
    if (bottom > world.size.y) DrawRectangleRec({view.x, world.size.y, view.width, bottom - world.size.y}, outside);
    if (bottom < world.size.y - 140) return;
    const int start = std::max(0, static_cast<int>(view.x / 77) - 1);
    for (int i = start; i * 77.0F < std::min(world.size.x, right + 77); ++i) {
        const Vec2 base{i * 77.0F + 20, world.size.y - 2};
        const float height = 30 + (i * 61 % 84);
        const float sway = std::sin(time * 1.3F + i * .7F) * 13;
        const auto color = Fade(Color{76, 117, 157, 255}, .57F * light.visibility({base.x, base.y - height / 2}));
        const Vector2 stem{base.x + sway * .45F, base.y - height * .58F};
        DrawLineEx(point(base), stem, 3, color);
        DrawLineEx(stem, {base.x + sway, base.y - height}, 2, color);
        DrawLineEx(stem, {base.x - 16 + sway * .66F, base.y - height * .82F}, 2, color);
    }
}

void draw_food(const World& world, Rectangle view, const WaterLight& light) {
    for (const auto& food : world.food) {
        if (!food.active() || !CheckCollisionCircleRec(point(food.position), 9, view)) continue;
        const auto zone = zone_at(world.depth_at(food.position));
        const Color color = zone == Zone::midnight ? Color{226, 155, 246, 255}
                          : zone == Zone::twilight ? Color{249, 178, 137, 255} : plankton;
        const float intensity = std::max(.38F, light.visibility(food.position));
        DrawCircleGradient(static_cast<int>(food.position.x), static_cast<int>(food.position.y), 9,
                           Fade(color, .38F * intensity), Fade(color, 0));
        DrawPoly(point(food.position), 4, Food::radius, 0, Fade(color, intensity));
    }
}

void draw_escape(const Agent& fish, float time, float opacity) {
    const auto pace = std::min(1.0F, static_cast<float>(length_squared(fish.velocity)) / (160 * 160));
    const Vec2 side{-fish.facing.y, fish.facing.x};
    for (int i = -1; i <= 1; ++i) {
        const float d = 2.0F + .21F * std::sin(time * 12 + i * 2 + fish.id % 17);
        const auto start = fish.position - fish.facing * (fish.body_size * d) + side * (i * fish.body_size * .39F);
        DrawLineEx(point(start), point(start - fish.facing * (fish.body_size * (.52F + .52F * pace))),
                   i == 0 ? 1.8F : 1.15F, Fade(prey_light, opacity * (i == 0 ? .90F : .65F)));
    }
}

void draw_hitboxes(const Agent& fish) {
    const auto shape = fish_geometry(fish.pose());
    DrawCircleLinesV(point(shape.back), shape.body_radius, SKYBLUE);
    DrawCircleLinesV(point(shape.front), shape.body_radius, SKYBLUE);
    DrawCircleLinesV(point(shape.mouth), shape.mouth_radius, GOLD);
}

struct EdgeThreat {
    Vec2 position{};
    double distance = std::numeric_limits<double>::infinity();
};
using Threats = std::array<EdgeThreat, 4>;

void register_threat(Threats& threats, const Agent& fish, Rectangle view, Vec2 center) {
    const Vec2 from = fish.position - center;
    const double distance = length_squared(from);
    const float margin = 225 + fish.body_size;
    if (!CheckCollisionCircleRec(point(fish.position), margin, view)) return;
    const double closing = -static_cast<double>(from.x) * fish.velocity.x -
                           static_cast<double>(from.y) * fish.velocity.y;
    if (closing <= 0) return;
    const float x = fish.position.x - (view.x + view.width / 2);
    const float y = fish.position.y - (view.y + view.height / 2);
    const auto side = std::abs(x / view.width) > std::abs(y / view.height) ? (x < 0 ? 0 : 1) : (y < 0 ? 2 : 3);
    if (distance < threats[side].distance) threats[side] = {fish.position, distance};
}

Rectangle hud_bounds(const Simulation& run) {
    auto bounds = school_panel;
    if (run.feeding_combo() > 1) bounds.height += 23;
    return bounds;
}

void draw_threats(const Threats& threats, Camera2D camera, float time, Rectangle hud) {
    const Vector2 origin{canvas_width * .5F, canvas_height * .5F};
    for (const auto& threat : threats) {
        if (!std::isfinite(threat.distance)) continue;
        const auto p = GetWorldToScreen2D(point(threat.position), camera);
        const float dx = p.x - origin.x, dy = p.y - origin.y;
        const float across = 462.0F / std::max(1.0F, std::abs(dx));
        const float down = 277.0F / std::max(1.0F, std::abs(dy));
        const float hit = std::min(across, down);
        Vector2 edge{origin.x + dx * hit, origin.y + dy * hit};
        // Slide along the same edge when it intersects a HUD card. Keep the true heading.
        if (CheckCollisionCircleRec(edge, 16, hud)) {
            if (across < down) {
                edge.y = hud.y + hud.height + 18;
            } else {
                edge.x = hud.x + hud.width + 18;
            }
        }
        const float angle = std::atan2(dy, dx);
        const auto arrow = [&](float forward, float side) {
            return Vector2{edge.x + forward * std::cos(angle) - side * std::sin(angle),
                           edge.y + forward * std::sin(angle) + side * std::cos(angle)};
        };
        DrawCircleGradient(static_cast<int>(edge.x), static_cast<int>(edge.y), 35,
                           Fade(danger_light, .46F + .20F * std::sin(time * 8)), Fade(danger_light, 0));
        DrawTriangle(arrow(13, 0), arrow(-8, -10), arrow(-8, 10), danger_light);
        DrawTriangle(arrow(6, 0), arrow(-5, -5), arrow(-5, 5), Color{255, 217, 221, 255});
    }
}

void draw_agents(const Simulation& run, const ViewState& state, Rectangle view, const WaterLight& light,
                 Threats& threats, bool& pursued) {
    // Reject the vast majority of the ocean before geometry and relationship work.
    const float margin = species_parameters(Species::leviathan).size * 3 + 4;
    const Rectangle nearby{view.x - margin, view.y - margin, view.width + 2 * margin, view.height + 2 * margin};
    for (const auto& fish : run.world().agents) {
        if (!CheckCollisionPointRec(point(fish.position), nearby)) continue;
        const bool player = fish.player();
        const bool on_screen = CheckCollisionPointRec(point(fish.position), view);
        const bool visible = CheckCollisionCircleRec(point(fish.position), fish.body_size * 2.9F + 3, view);
        const auto relation = player ? FoodRelation::swallow : food_relation(run.body_size(), fish.body_size);
        if (!on_screen && relation == FoodRelation::danger) register_threat(threats, fish, view, light.center);
        if (!visible) continue;
        Color tint = species_tints[static_cast<std::size_t>(fish.species)];
        const bool edible = !player && relation == FoodRelation::swallow;
        if (edible) tint = ColorLerp(tint, prey_light, .90F);
        pursued = pursued || fish.motion == Motion::hunting_player;
        if (fish.motion == Motion::hunting_player) tint = ColorLerp(tint, danger_light, .78F);
        const float visibility = player ? 1 : light.visibility(fish.position);
        if (luminous(fish.species) && visibility < .99F) {
            draw_creature(fish, state.time, tint, (1 - visibility) * .68F, 1, true);
        }
        if (visibility < .04F) continue;
        if (edible && fish.body_size >= 6) {
            // A small feathered mint halo reads as prey, without adding another threat ring.
            DrawCircleGradient(static_cast<int>(fish.position.x), static_cast<int>(fish.position.y),
                               fish.body_size * 1.66F, Fade(prey_light, .32F * visibility), Fade(prey_light, 0));
        }
        if (fish.motion == Motion::fleeing) draw_escape(fish, state.time, visibility);
        draw_relation(fish, relation, state.time, visibility);
        float scale = 1;
        if (player) {
            const float pulse = state.menu == Menu::evolving ? std::sin(PI * state.evolution_time / evolution_duration) : 0;
            scale += .38F * pulse;
            if (run.sprinting() || pulse > 0) {
                DrawCircleGradient(static_cast<int>(fish.position.x), static_cast<int>(fish.position.y),
                                   fish.body_size * (1.85F + pulse),
                                   Fade(tint, .20F + .48F * pulse), Fade(tint, 0));
            }
        }
        draw_creature(fish, state.time, tint, visibility, scale);
        if (state.hitboxes) draw_hitboxes(fish);
    }
}

struct HudPulse { float meal = 0; float lost = 0; float birth = 0; };

HudPulse draw_feedback(const UiFont& font, std::span<const Feedback> cues, std::uint64_t tick, Rectangle view) {
    HudPulse pulse;
    for (const auto& cue : cues) {
        if (cue.cue == Cue::none) continue;
        const float age = static_cast<float>(tick - cue.tick) / CombatFeedback::lifetime;
        if (age >= 1) continue;
        const float strength = (1 - age) * (1 - age);
        if (cue.cue == Cue::meal || cue.cue == Cue::impact) pulse.meal = std::max(pulse.meal, strength);
        if (cue.cue == Cue::lost) pulse.lost = std::max(pulse.lost, strength);
        if (cue.cue == Cue::birth) pulse.birth = std::max(pulse.birth, 1 - age);
        if (!CheckCollisionCircleRec(point(cue.position), 100, view)) continue;
        if (cue.cue == Cue::lost) {
            DrawCircleGradient(static_cast<int>(cue.position.x), static_cast<int>(cue.position.y), 42 + 18 * age,
                               Fade(danger_light, .8F * strength), Fade(danger_light, 0));
            DrawRing(point(cue.position), 10 + 30 * age, 12 + 30 * age, 0, 360, 30,
                     Fade(danger_light, strength));
        } else if (cue.cue == Cue::birth) {
            DrawCircleGradient(static_cast<int>(cue.position.x), static_cast<int>(cue.position.y), 34,
                               Fade(school_light, .6F * strength), Fade(school_light, 0));
            font.text("+1", cue.position.x - 9, cue.position.y - 30 - 26 * age, 22,
                      Fade(school_light, 1 - age));
        } else if (cue.cue == Cue::streak) {
            font.text(TextFormat("%u kills", cue.count), cue.position.x - 23, cue.position.y - 39 - 32 * age,
                      20, Fade(plankton, 1 - age));
        } else if (cue.cue == Cue::charge) {
            const auto tint = Fade(Color{122, 221, 255, 255}, 1 - age);
            const auto p = point(cue.position);
            const float size = 14 + age * 28;
            DrawRing(p, size, size + 2, 35, 300, 22, tint);
            font.text("3x", p.x + 13 + 9 * age, p.y - 27 - 15 * age, 22, tint);
        } else if (cue.cue == Cue::impact) {
            const float ring = 11 + 63 * age;
            DrawRing(point(cue.position), ring, ring + 2.4F, 0, 360, 32, Fade(plankton, strength));
            for (int i = 0; i < 17; ++i) {
                const float angle = i * 2.4F + (cue.tick % 7);
                const float spread = 7 + std::sqrt(age) * (37 + (i * 17 % 39));
                const Vector2 spark{cue.position.x + spread * std::cos(angle),
                                    cue.position.y + spread * std::sin(angle)};
                DrawPoly(spark, 4, (i % 3 == 0 ? 4.8F : 2.2F) * (1 - age * .55F), i * 31,
                         Fade(i % 3 == 0 ? plankton : school_light, 1 - age));
            }
        } else {
            const Color color = cue.cue == Cue::meal ? school_light : plankton;
            for (int i = 0; i < (cue.cue == Cue::meal ? 6 : 3); ++i) {
                const float angle = i * 2.40F + (cue.tick % 15);
                const float radius = 4 + age * (19 + i * 4);
                const Vector2 spark{cue.position.x + radius * std::cos(angle), cue.position.y + radius * std::sin(angle)};
                DrawCircleSector(spark, 2.6F - age, 0, 360, 8, Fade(color, strength));
            }
        }
    }
    return pulse;
}

void draw_hud(const UiFont& font, const Simulation& run, HudPulse pulse, float depth) {
    const auto label = [&](const char* value, float x, float y, Color color = interface_muted) {
        font.text(value, x, y, 12, color, 1.05F);
    };
    draw_panel(hud_bounds(run));
    label("SCHOOL", 38, 33);
    font.text(TextFormat("%zu", run.population()), 36, 47, 36,
              ColorLerp(school_light, danger_light, pulse.lost));
    font.text(TextFormat("/ %zu fish", Simulation::player_limit), 87, 59, 14, interface_muted);
    if (pulse.birth > 0) {
        font.text("+1", 118, 37 - 5 * (1 - pulse.birth), 15, Fade(school_light, pulse.birth));
    }
    label("DEPTH", 156, 33);
    const auto pct = TextFormat("%.0f%%", depth * 100);
    font.text(pct, 294 - font.width(pct, 14), 31, 14, violet);
    font.text(zone_parameters(zone_at(depth)).name, 155, 54, 18);
    DrawLineEx({38, 84}, {296, 84}, 1, Fade(interface_muted, .19F));
    const auto growth = run.growth_needed();
    label(TextFormat("LEVEL %u", run.level()), 38, 94, violet);
    draw_meter({111, 100, 184, 5}, growth > 0 ? run.growth() / growth : 1, violet);
    label(run.population() == Simulation::player_limit ? "NEXT FISH / FULL" : "NEXT FISH", 38, 121);
    label(run.sprinting() ? "SPRINTING" : "STAMINA", 170, 121, run.sprinting() ? school_light : interface_muted);
    const auto meal = ColorLerp(school_light, WHITE, pulse.meal);
    if (pulse.meal > .01F) {
        DrawRectangleRounded({37, 139 - 2 * pulse.meal, 122, 11 + 4 * pulse.meal},
                             1, 5, Fade(meal, .20F * pulse.meal));
    }
    draw_meter({38, 143 - 2 * pulse.meal, 120, 5 + 4 * pulse.meal},
               run.breeding() / Simulation::breeding_goal, meal);
    draw_meter({170, 143, 125, 5}, static_cast<float>(run.stamina()) / run.effects().sprint_capacity,
               run.sprinting() ? school_light : Color{116, 206, 244, 255});
    if (run.feeding_combo() > 1) {
        label(TextFormat("COMBO  %u", run.feeding_combo()), 38, 163, violet);
        const char* multiplier = TextFormat("%.1fx growth", run.growth_multiplier());
        font.text(multiplier, 295 - font.width(multiplier, 13), 161, 13, interface_text);
    }
}

void draw_overlay(const UiFont& font, const char* title, const char* detail) {
    DrawRectangle(0, 0, canvas_width, canvas_height, Fade(interface_ink, .74F));
    draw_panel({219, 212, 522, 181});
    font.text(title, 243, 225, 47);
    font.text(detail, 246, 284, 17, interface_muted);
}

void draw_pressure(bool pursued, const ViewState& state) {
    if (!pursued && state.loss_flash <= 0) return;
    const float pulse = pursued ? .16F + .10F * std::sin(state.time * 7.0F) : 0.0F;
    const Color red = Fade(Color{132, 10, 37, 255}, pulse + .42F * state.loss_flash);
    const Color clear = Fade(red, 0);
    constexpr int rim = 101;
    DrawRectangleGradientV(0, 0, canvas_width, rim, red, clear);
    DrawRectangleGradientV(0, canvas_height - rim, canvas_width, rim, clear, red);
    DrawRectangleGradientH(0, 0, rim, canvas_height, red, clear);
    DrawRectangleGradientH(canvas_width - rim, 0, rim, canvas_height, clear, red);
}

void draw_game(const UiFont& font, const Simulation& run, Camera2D camera, const ViewState& state) {
    const auto& world = run.world();
    const auto center = run.game_over() ? Vec2{camera.target.x, camera.target.y} : run.school_center();
    const auto depth = world.depth_at(center);
    const WaterLight light{center, smooth(.58F, .60F, depth), 258.0F * run.effects().perception};
    const auto view = camera_view(camera);
    draw_water(world, view, camera, light, state.time);
    BeginMode2D(camera);
    draw_water_marks(view, light, state.time);
    draw_boundaries(world, view, light, state.time);
    draw_landmarks(world, view, state.time);
    draw_food(world, view, light);
    Threats threats{};
    bool pursued = false;
    draw_agents(run, state, view, light, threats, pursued);
    const auto pulse = draw_feedback(font, state.feedback, run.tick(), view);
    EndMode2D();
    draw_pressure(pursued, state);
    if (!run.game_over()) {
        draw_landmark_marker(font, world, center, camera, view, hud_bounds(run));
        draw_threats(threats, camera, state.time, hud_bounds(run));
        draw_hud(font, run, pulse, depth);
    }
    if (state.developer_info) {
        draw_panel(developer_panel);
        const auto& config = run.execution();
        const auto backend = backend_names[static_cast<std::size_t>(config.backend)];
        font.text(TextFormat("%s / %zu workers / %zu fish", backend.data(), config.workers, world.agents.size()),
                  680, 110, 14);
        font.text(TextFormat("%d FPS / %.2f ms per tick", state.fps, state.last_tick_ms.value_or(0)),
                  680, 130, 14, interface_muted);
    }
    switch (state.menu) {
    case Menu::evolution: draw_evolution(font, run); break;
    case Menu::paused: draw_overlay(font, "Paused", "Esc to resume."); break;
    case Menu::restart: draw_overlay(font, "Restart?", "Your current school will be lost."); break;
    case Menu::victory: draw_overlay(font, "Victory", "You ate the Leviathan. Keep exploring."); break;
    case Menu::extinct: draw_overlay(font, "Game Over", "Your school has gone extinct."); break;
    default: break;
    }
}

}  // namespace

void draw_frame(const UiFont& font, const Simulation& run, Camera2D camera, const ViewState& state,
                RenderTexture2D canvas, Rectangle viewport) {
    if (!state.hold_picture) {
        BeginTextureMode(canvas);
        if (is_front_page(state.menu)) draw_front_page(font, state.menu, state.time, state.audio_status);
        else {
            // Only this camera copy shakes; input always uses the unshaken camera.
            camera.offset.x += 5.0F * state.shake * std::sin(state.time * 89.0F);
            camera.offset.y += 4.0F * state.shake * std::cos(state.time * 111.0F);
            draw_game(font, run, camera, state);
        }
        draw_buttons(font, layout(state.menu, run), state.mouse);
        EndTextureMode();
    }

    BeginDrawing();
    ClearBackground(interface_ink);
    DrawTexturePro(canvas.texture, {0, 0, static_cast<float>(canvas_width), -static_cast<float>(canvas_height)},
                   viewport, {}, 0, WHITE);
    EndDrawing();
}

}  // namespace abyss
