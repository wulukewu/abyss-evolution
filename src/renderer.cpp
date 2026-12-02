#include "renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace abyss {
namespace {

constexpr Color shallow_water{41, 130, 137, 255};
constexpr Color twilight_water{15, 52, 78, 255};
constexpr Color deep_water{6, 13, 32, 255};
constexpr Color water_mark{125, 183, 192, 48};
constexpr Color panel{5, 20, 32, 232};
constexpr Color text{219, 241, 236, 255};
constexpr Color caption{153, 196, 199, 255};
constexpr Color player_color{164, 247, 213, 255};
constexpr Color schooling_color{74, 177, 186, 255};
constexpr Color food_color{255, 202, 119, 255};
constexpr Color danger_color{255, 137, 118, 255};

Vector2 draw_position(Vec2 position) {
    return {position.x, position.y};
}

Rectangle camera_view(Camera2D camera) {
    const Vector2 upper_left = GetScreenToWorld2D({0.0F, 0.0F}, camera);
    return {upper_left.x, upper_left.y, canvas_width / camera.zoom, canvas_height / camera.zoom};
}

void draw_water(const World& world, Rectangle view) {
    const auto water_color = [](float depth) {
        const float light = std::clamp(depth / 0.64F, 0.0F, 1.0F);
        const float dark = std::clamp((depth - 0.32F) / 0.58F, 0.0F, 1.0F);
        return ColorLerp(ColorLerp(shallow_water, twilight_water, light), deep_water, dark);
    };
    const int height = canvas_height;
    const auto sample = [&](int y) { return water_color((view.y + y * view.height / height) / world.size.y); };
    // Match palette to world depth, even while the viewport straddles a zone.
    for (int top = 0; top < height; top += 30) {
        const int bottom = std::min(top + 30, height);
        DrawRectangleGradientV(0, top, canvas_width, bottom - top, sample(top), sample(bottom));
    }
    const float surface_light = std::clamp(1.0F - view.y / (world.size.y * 0.36F), 0.0F, 1.0F);
    if (surface_light > 0.0F) {
        constexpr float spacing = 208.0F;
        const float drift = std::fmod(view.x * 0.26F, spacing);
        for (int beam = -1; beam <= canvas_width / spacing + 1; ++beam) {
            const float x = beam * spacing - drift;
            const float width = 20.0F + 7.0F * (beam & 3);
            const float end = std::min(static_cast<float>(height), 115.0F + surface_light * height);
            DrawTriangle({x, 0.0F}, {x + end * 0.40F, end}, {x + width, 0.0F},
                         Fade(Color{177, 248, 220, 255}, 0.09F * surface_light));
            DrawTriangle({x + 4, 0.0F}, {x + end * 0.38F, end * 0.75F}, {x + width * 0.58F, 0.0F},
                         Fade(Color{201, 253, 229, 255}, 0.06F * surface_light));
        }
    }
}

void draw_water_marks(Rectangle view, std::uint64_t tick) {
    for (const int spacing : {52, 117}) {
        const float parallax = spacing == 52 ? 0.55F : 0.85F;
        const int first_row = static_cast<int>(std::floor(view.y * parallax / spacing)) - 1;
        const int first_column = static_cast<int>(std::floor(view.x * parallax / spacing)) - 1;
        for (int row = first_row; row <= first_row + view.height / spacing + 3; ++row) {
            for (int column = first_column; column <= first_column + view.width / spacing + 3; ++column) {
                const auto noise = static_cast<std::uint32_t>(row) * 73856093u ^
                    static_cast<std::uint32_t>(column) * 19349663u;
                const float relative_x = (view.x * (1.0F - parallax)) + column * spacing;
                const float relative_y = (view.y * (1.0F - parallax)) + row * spacing;
                const float drift = static_cast<float>(std::sin(tick * 0.011 + noise % 37u)) * 4.5F;
                DrawCircleV({relative_x + noise % spacing + drift, relative_y + (noise >> 8) % spacing},
                            spacing == 52 ? 0.85F : 1.5F, Fade(water_mark, spacing == 52 ? 0.46F : 0.85F));
            }
        }
    }
}

void draw_seafloor(const World& world, Rectangle view, std::uint64_t tick) {
    if (view.y + view.height < world.size.y - 140.0F) return;
    const int first = std::max(0, static_cast<int>(view.x / 64.0F) - 1);
    for (int slot = first; slot * 64.0F < std::min(world.size.x, view.x + view.width + 64.0F); ++slot) {
        const float x = slot * 64.0F + 20;
        const float y = world.size.y - 2;
        const float height = 30.0F + (slot * 61 % 84);
        const float sway = static_cast<float>(std::sin(tick * 0.022 + slot * 0.7)) * 13.0F;
        constexpr Color coral{32, 69, 92, 130};
        const Vector2 stem{x + sway * 0.45F, y - height * 0.58F};
        DrawLineEx({x, y}, stem, 3, coral);
        DrawLineEx(stem, {x + sway, y - height}, 2, coral);
        DrawLineEx(stem, {x - 16 + sway * 0.66F, y - height * 0.82F}, 2, coral);
        DrawLineEx({x, y - height * 0.3F}, {x + 18 + sway, y - height * 0.68F}, 2, coral);
    }
}

void draw_world_edge(const World& world, Rectangle view) {
    constexpr Color outside{4, 13, 23, 255};
    const float right = view.x + view.width;
    const float bottom = view.y + view.height;
    DrawRectangleRec({view.x, view.y, std::max(0.0F, -view.x), view.height}, outside);
    DrawRectangleRec({world.size.x, view.y, std::max(0.0F, right - world.size.x), view.height}, outside);
    DrawRectangleRec({view.x, view.y, view.width, std::max(0.0F, -view.y)}, outside);
    DrawRectangleRec({view.x, world.size.y, view.width, std::max(0.0F, bottom - world.size.y)}, outside);
    DrawRectangleLinesEx({0.0F, 0.0F, world.size.x, world.size.y}, 4.0F, Color{68, 119, 132, 255});
}

void draw_fish(const Agent& agent, const EvolutionEffects& evolution, std::uint64_t tick, bool controlled) {
    const Color tint = agent.species == Species::apex_predator ? Color{185, 106, 230, 255}
                     : agent.species == Species::hunter ? Color{250, 141, 105, 255}
                     : agent.colony == player_colony ? player_color : schooling_color;
    const float hurt = agent.hurt_ticks != 0 ? 0.60F : 0.0F;
    const Color fish_color = ColorLerp(ColorLerp(tint, deep_water, 0.23F), RAYWHITE, hurt);
    const Vec2 side{-agent.facing.y, agent.facing.x};
    const auto point = [&](float forward, float across) {
        return draw_position(agent.position + (agent.facing * forward + side * across) * agent.body_size);
    };
    const double swim_speed = std::sqrt(length_squared(agent.velocity));
    const double amplitude = std::min(0.27, 0.04 + swim_speed * 0.0014);
    const bool predator = agent.species == Species::hunter || agent.species == Species::apex_predator;
    const float tail_span = agent.species == Species::apex_predator ? 0.95F : predator ? 0.66F : 0.57F;
    const float tail_end = agent.species == Species::schooling_fish ? -1.52F : predator ? -1.88F : -1.74F;
    const auto tail_swing = static_cast<float>(std::sin(tick * (predator ? 0.16 : 0.25) + agent.id * 0.67) * amplitude);

    if (controlled) {
        const float radius = agent.body_size * 1.54F;
        DrawRing(draw_position(agent.position), radius - 1.6F, radius, 54, 126, 16, Fade(tint, 0.90F));
    }

    DrawTriangle(point(-0.58F, 0.0F), point(tail_end, -tail_span + tail_swing),
                 point(tail_end + 0.35F, tail_swing), Fade(tint, 0.80F));
    DrawTriangle(point(-0.58F, 0.0F), point(tail_end + 0.35F, tail_swing),
                 point(tail_end + (predator ? 0.22F : 0.0F), tail_span + tail_swing), Fade(tint, 0.64F));
    if (predator) {
        DrawTriangle(point(0.38F, -0.30F), point(-0.37F, -1.06F),
                     point(-0.65F, -0.27F), Fade(tint, 0.76F));
    }
    DrawTriangle(point(0.14F, 0.36F), point(-0.66F, 0.38F), point(-0.69F, 0.76F),
                 Fade(tint, predator ? 0.72F : 0.52F));
    const auto geometry = fish_geometry(agent.pose());
    DrawLineEx(draw_position(geometry.back), draw_position(geometry.front), geometry.body_radius * 2.0F, fish_color);
    DrawCircleV(draw_position(geometry.back), geometry.body_radius, fish_color);
    DrawCircleV(draw_position(geometry.front), geometry.body_radius, fish_color);
    const Color line = ColorLerp(tint, RAYWHITE, 0.40F);
    if (predator) {
        DrawLineEx(point(-0.67F, -0.20F), point(0.55F, -0.23F), 2.3F, Fade(line, 0.76F));
    } else {
        for (int spot = 0; spot < 3; ++spot) {
            DrawCircleV(point(-0.49F + 0.32F * spot, 0.15F),
                        std::max(1.0F, agent.body_size * (0.075F + spot * 0.015F)), line);
        }
    }
    if (evolution.speed != 1.0F || evolution.defense != 1.0F) {
        DrawLineEx(point(-0.35F, -0.37F), point(0.50F, -0.41F), 2.0F,
                   evolution.defense != 1.0F ? SKYBLUE : Fade(line, 0.90F));
    }
    if (evolution.metabolism != 1.0F || evolution.depth_stress != 1.0F) {
        const Color glow = evolution.depth_stress != 1.0F ? Color{135, 166, 255, 255} : line;
        DrawLineEx(point(-0.43F, 0.30F), point(0.48F, 0.31F), 2.0F, glow);
    }
    if (evolution.perception != 1.0F || evolution.birth_cost != 36.0F) {
        DrawCircleV(point(0.16F, -0.28F), agent.body_size * 0.14F, line);
    }
    if (agent.colony == player_colony && agent.birth_cooldown > 280) {
        const float shimmer = (agent.birth_cooldown - 280) / 20.0F;
        DrawCircleLinesV(draw_position(agent.position), agent.body_size * (2.0F - 0.7F * shimmer),
                         Fade(tint, 0.55F * shimmer));
    }
    if (agent.bite_ticks != 0) {
        DrawCircleV(draw_position(geometry.mouth), geometry.mouth_radius, Color{255, 226, 149, 255});
    }
    DrawCircleV(point(0.66F, -0.15F), std::max(1.4F, agent.body_size * 0.13F), deep_water);
    DrawCircleV(point(0.70F, -0.17F), std::max(0.7F, agent.body_size * 0.045F), RAYWHITE);
}

void draw_hud(const Agent& player) {
    DrawRectangleRec(leader_panel, panel);
    DrawText("LEADER", 37, 32, 14, caption);
    DrawText(TextFormat("Health  %.0f / %.0f", player.health, max_health(player)), 37, 52, 16, text);
    DrawRectangle(37, 72, 228, 4, Color{53, 52, 65, 255});
    DrawRectangle(37, 72, static_cast<int>(228 * player.health / max_health(player)), 4, danger_color);
    DrawText(TextFormat("Energy  %.0f", player.energy), 37, 83, 16, text);
    DrawRectangle(37, 103, 228, 4, Color{36, 65, 76, 255});
    DrawRectangle(37, 103, static_cast<int>(228 * player.energy / Simulation::max_energy), 4, player_color);

    const int controls_width = MeasureText(controls_text, 16);
    DrawRectangle(24, canvas_height - 48, controls_width + 28, 29, panel);
    DrawText(controls_text, 38, canvas_height - 41, 16, text);
}

void draw_objective(const Simulation& simulation, const Agent& leader, bool demo) {
    const auto& progress = simulation.progress();
    const auto& world = simulation.world();
    const float depth = world.depth_at(leader.position);
    const Zone zone = zone_at(depth);
    constexpr int x = static_cast<int>(objective_panel.x);
    DrawRectangleRec(objective_panel, panel);
    DrawText(demo ? TextFormat("DEMO  /  %s", zone_parameters(zone).name)
                  : TextFormat("%s  /  %.0f%%", zone_parameters(zone).name, depth * 100.0F),
             x + 13, 84, 15, caption);
    if (progress.reached(Milestone::deep_survival)) {
        DrawText("Deep survival achieved", x + 13, 111, 18, player_color);
        DrawText("The ocean is yours to explore.", x + 13, 145, 15, text);
        DrawRectangle(x + 13, 174, 233, 3, player_color);
    } else if (demo || zone == Zone::midnight) {
        DrawText("Survive in Midnight", x + 13, 107, 20, text);
        const auto ready = std::ranges::count_if(world.agents, [&](const Agent& member) {
            return member.colony == player_colony && member.energy >= Simulation::survival_energy &&
                zone_at(world.depth_at(member.position)) == Zone::midnight;
        });
        DrawText(TextFormat("%td / %zu at %.0f+ energy (incl. you)", ready, Simulation::survival_population,
                            Simulation::survival_energy), x + 13, 136, 14, caption);
        DrawText(TextFormat("%.1f / %.0f s", progress.midnight_ticks * Simulation::step_seconds,
                            Simulation::survival_ticks * Simulation::step_seconds),
                 x + 13, 153, 18, player_color);
        DrawRectangle(x + 13, 174, 233, 3, Color{44, 78, 96, 255});
        DrawRectangle(x + 13, 174, 233 * progress.midnight_ticks / Simulation::survival_ticks, 3, player_color);
    } else {
        const bool first_food = leader.food_eaten == 0 && simulation.population() == 1;
        const bool single = simulation.population() == 1;
        DrawText(first_food ? "Take your first bite" : single ? "Grow your colony" : "Prepare to dive",
                 x + 13, 109, 20, text);
        DrawText(first_food ? "Swim into the gold plankton." :
                 single ? "Keep eating to breed." : "Feed your group before diving.",
                 x + 13, 139, 15, text);
        DrawText("Goal: survive deeper as a colony", x + 13, 161, 13, caption);
    }
}

void draw_run_overlay(const char* title, const char* message) {
    DrawRectangle(0, 0, canvas_width, canvas_height, Color{3, 10, 19, 190});
    DrawRectangle(219, 226, 522, 163, panel);
    DrawRectangle(219, 226, 522, 4, player_color);
    DrawText(title, 244, 250, 34, text);
    DrawText(message, 245, 296, 17, caption);
}

void draw_evolution() {
    DrawRectangle(0, 0, canvas_width, canvas_height, Color{3, 10, 19, 195});
    DrawRectangle(183, 132, 594, 340, panel);
    DrawRectangle(183, 132, 594, 4, player_color);
    DrawText("Colony evolution", 211, 153, 30, text);
    DrawText("Choose one trait. Your whole colony inherits it.", 212, 191, 17, caption);
}

void draw_title() {
    DrawRectangleGradientH(0, 0, 660, canvas_height, Color{4, 16, 32, 251}, Color{4, 16, 32, 0});
    DrawRectangle(104, 126, 43, 2, player_color);
    DrawText("A COLONY SURVIVAL GAME", 160, 119, 16, caption);
    DrawTextEx(GetFontDefault(), "ABYSS", {98, 158}, 70, 4.5F, text);
    DrawTextEx(GetFontDefault(), "E V O L U T I O N", {107, 235}, 23, 2.0F, player_color);
    DrawText("Start with one fish. Swim, feed and grow a colony.", 104, 291, 16, text);
    DrawText("Guide with the mouse. Dive when your colony is ready.", 104, 315, 16, caption);
    DrawText("SUNLIGHT", 790, 194, 14, text);
    DrawText("TWILIGHT", 790, 303, 14, caption);
    DrawText("MIDNIGHT", 790, 412, 14, caption);
    DrawLineEx({774, 202}, {774, 419}, 1, Fade(caption, 0.54F));
    for (const float y : {202.0F, 311.0F, 420.0F}) DrawCircleV({774, y}, 3.0F, player_color);
}
const char* species_name(Species species) {
    switch (species) {
    case Species::reef_swimmer: return "Reef swimmer";
    case Species::schooling_fish: return "Schooling fish";
    case Species::hunter: return "Hunter";
    case Species::apex_predator: return "Apex predator";
    }
    return "Fish";
}

bool pursuing_colony(const Simulation& simulation, const Agent& hunter) {
    if (hunter.colony == player_colony) return false;
    const auto* victim = simulation.find_agent(hunter.bite_target);
    return victim && victim->colony == player_colony && can_bite(hunter, *victim);
}

const char* bite_hint(BiteStatus status) {
    switch (status) {
    case BiteStatus::no_target: return "Click a fish to start a hunt";
    case BiteStatus::unavailable: return "Prey is no longer in reach";
    case BiteStatus::approach: return "Approach mouth-first";
    case BiteStatus::ready: return "Mouth aligned: bite ready";
    case BiteStatus::cooldown: return "Bite recovering";
    case BiteStatus::low_energy: return "Not enough energy to bite";
    }
    return "";
}

const char* scavenge_hint(ScavengeStatus status) {
    switch (status) {
    case ScavengeStatus::unavailable: return "Cannot feed on these remains";
    case ScavengeStatus::approach: return "Swim into the remains to feed";
    case ScavengeStatus::ready: return "Sharing: hungriest fish feeds first";
    case ScavengeStatus::cooldown: return "Digesting: wait for your next share";
    case ScavengeStatus::full: return "Too full to take a share";
    }
    return "";
}

Rectangle draw_context(Vector2 anchor, const char* title, const char* detail, Color emphasis,
                       const std::array<Rectangle, 3>& occupied) {
    const int width = std::max(MeasureText(title, 15), MeasureText(detail, 14)) + 18;
    const int x = std::clamp(static_cast<int>(anchor.x) - width / 2, 8, canvas_width - width - 8);
    constexpr int max_y = canvas_height - 94;
    for (const int offset : {0, 44, -44, 88, -88, 132, -132}) {
        const int y = std::clamp(static_cast<int>(anchor.y) + offset, 8, max_y);
        const Rectangle bounds{static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), 40};
        if (std::ranges::any_of(occupied, [&](Rectangle other) { return CheckCollisionRecs(bounds, other); })) {
            continue;
        }
        DrawRectangleRec(bounds, panel);
        DrawText(title, x + 9, y + 5, 15, emphasis);
        DrawText(detail, x + 9, y + 22, 14, text);
        return bounds;
    }
    return {};
}

void draw_feedback(const ViewState& state, std::uint64_t tick, Camera2D camera,
                   const std::array<Rectangle, 3>& context) {
    std::array<Rectangle, 6> occupied{};
    std::size_t labels = 0;
    constexpr std::array priority{Cue::successor, Cue::member_lost, Cue::starved, Cue::hurt,
                                  Cue::prey_down, Cue::bite, Cue::scavenge, Cue::plankton};
    for (const Cue kind : priority) {
        for (const auto& cue : state.feedback) {
            if (cue.cue != kind || tick - cue.tick >= CombatFeedback::lifetime) continue;
            const auto point = GetWorldToScreen2D(draw_position(cue.position), camera);
            if (point.x < 0 || point.x >= canvas_width || point.y < 0 || point.y >= canvas_height) continue;
            const float age = static_cast<float>(tick - cue.tick) / CombatFeedback::lifetime;
            const char* label = "";
            Color color = player_color;
            float rise = 27.0F;
            switch (kind) {
            case Cue::none: break;
            case Cue::bite: label = TextFormat("Bite -%.0f HP", cue.amount); color = food_color; break;
            case Cue::hurt: label = TextFormat("Colony hit -%.0f HP", cue.amount); color = danger_color; break;
            case Cue::plankton:
                label = cue.amount >= 0.5F ? TextFormat("Plankton +%.0f energy", cue.amount) : "Plankton eaten";
                break;
            case Cue::scavenge: label = TextFormat("Shared +%.0f energy", cue.amount); color = food_color; break;
            case Cue::prey_down: label = "Prey down"; color = food_color; rise = 52.0F; break;
            case Cue::member_lost: label = "Colony member lost"; color = danger_color; rise = 52.0F; break;
            case Cue::starved: label = "Starved"; color = danger_color; rise = 52.0F; break;
            case Cue::successor: label = "New leader"; rise = 52.0F; break;
            }
            const int width = MeasureText(label, 14) + 14;
            const int x = std::clamp(static_cast<int>(point.x) - width / 2, 4, canvas_width - width - 4);
            const float y = point.y - rise - 22.0F * age;
            const float opacity = std::min(1.0F, (1.0F - age) * 3.0F);
            for (const float offset : {0.0F, -22.0F, -44.0F, -66.0F, 40.0F, 62.0F}) {
                const Rectangle bounds{static_cast<float>(x), y + offset, static_cast<float>(width), 20};
                if (bounds.y < 8 || bounds.y > 534 ||
                    CheckCollisionRecs(bounds, {24, 22, 254, 232}) ||
                    CheckCollisionRecs(bounds, objective_panel) ||
                    (state.developer_info && CheckCollisionRecs(bounds, developer_panel)) ||
                    (state.notice && CheckCollisionRecs(bounds, zone_notice_bounds)) ||
                    std::ranges::any_of(context, [&](Rectangle other) { return CheckCollisionRecs(bounds, other); }) ||
                    std::any_of(occupied.begin(), occupied.begin() + labels, [&](Rectangle other) {
                        return CheckCollisionRecs(bounds, other);
                    })) continue;
                DrawRectangleRec(bounds, Fade(panel, opacity * 0.92F));
                DrawText(label, x + 7, static_cast<int>(bounds.y) + 3, 14, Fade(color, opacity));
                occupied[labels++] = bounds;
                if (labels == occupied.size()) return;
                break;
            }
        }
    }
}

void draw_fish_feedback(const Agent& agent, bool targeted, bool hovered, bool hitboxes) {
    const auto geometry = fish_geometry(agent.pose());
    if (targeted || hovered) {
        const float radius = agent.body_size * 1.60F;
        for (int quadrant = 0; quadrant < 4; ++quadrant) {
            const float angle = quadrant * 90.0F + 22.5F;
            DrawRing(draw_position(agent.position), radius - 2.0F, radius, angle, angle + 45.0F, 12,
                     targeted ? Color{255, 157, 104, 255} : Color{207, 235, 227, 160});
        }
    }
    if (targeted || agent.hurt_ticks != 0) {
        DrawRectangleV({agent.position.x - 22.0F, agent.position.y - agent.body_size - 15.0F}, {44, 4}, panel);
        DrawRectangleV({agent.position.x - 22.0F, agent.position.y - agent.body_size - 15.0F},
                       {44.0F * agent.health / max_health(agent), 4}, Color{255, 163, 109, 255});
    }
    if (hitboxes) {
        constexpr Color outline{128, 237, 238, 255};
        const Vec2 normal{-agent.facing.y * geometry.body_radius, agent.facing.x * geometry.body_radius};
        DrawCircleLinesV(draw_position(geometry.back), geometry.body_radius, outline);
        DrawCircleLinesV(draw_position(geometry.front), geometry.body_radius, outline);
        DrawLineV(draw_position(geometry.back + normal), draw_position(geometry.front + normal), outline);
        DrawLineV(draw_position(geometry.back - normal), draw_position(geometry.front - normal), outline);
        DrawCircleLinesV(draw_position(geometry.mouth), geometry.mouth_radius, GOLD);
    }
}

}  // namespace

void draw_frame(const Simulation& simulation, Camera2D camera, const ViewState& state,
                RenderTexture2D canvas, Rectangle viewport) {
    const World& world = simulation.world();
    const Agent* leader = simulation.leader();
    const auto tick = simulation.tick();
    const Rectangle view = camera_view(camera);
    BeginTextureMode(canvas);
    draw_water(world, view);
    BeginMode2D(camera);
    draw_water_marks(view, tick);
    draw_seafloor(world, view, tick);
    draw_world_edge(world, view);

    for (const Carcass& carcass : world.carcasses) {
        const Vector2 center = draw_position(carcass.position);
        if (CheckCollisionCircleRec(center, carcass.radius + 9.0F, view)) {
            const float richness = std::clamp(carcass.energy / 68.0F, 0.22F, 1.0F);
            constexpr Color amber{248, 174, 113, 255};
            DrawCircleV(center, carcass.radius + 5.0F, Fade(amber, 0.24F * richness));
            DrawCircleV(center, carcass.radius, ColorLerp(deep_water, amber, 0.45F + 0.55F * richness));
            for (float cut : {-0.45F, 0.08F, 0.54F}) {
                DrawLineEx({center.x + cut * carcass.radius - 3, center.y - carcass.radius * 0.61F},
                           {center.x + cut * carcass.radius + 1, center.y + carcass.radius * 0.45F}, 1.5F,
                           Fade(food_color, richness * 0.8F));
            }
            if (carcass.ticks_left > Carcass::lifetime - 20) {
                const float age = (Carcass::lifetime - carcass.ticks_left) / 20.0F;
                DrawCircleLinesV(center, carcass.radius + 24.0F * age, Fade(amber, 0.7F * (1.0F - age)));
            }
            const float shares = carcass.energy / Carcass::max_share;
            const float left = center.x - 2.5F * std::ceil(shares);
            for (int share = 0; share < std::min(shares, 12.0F); ++share) {
                const Vector2 mark{left + 5.0F * share, center.y + carcass.radius + 6.0F};
                DrawRectangleV(mark, {4.0F * std::min(1.0F, shares - share), 3}, food_color);
            }
        }
    }
    for (const Food& food : world.food) {
        const Vector2 center = draw_position(food.position);
        if (food.active() && CheckCollisionCircleRec(center, Food::radius + 3.0F, view)) {
            const Zone zone = zone_at(world.depth_at(food.position));
            const Color color = zone == Zone::midnight ? Color{250, 164, 215, 255}
                              : zone == Zone::twilight ? Color{255, 178, 130, 255} : food_color;
            DrawCircleV(center, Food::radius + 3.0F, Fade(color, 0.16F));
            DrawCircleV(center, Food::radius, color);
        }
    }
    for (const Agent& agent : world.agents) {
        if (&agent != leader && CheckCollisionCircleRec(draw_position(agent.position),
                                                       2.0F * agent.body_size, view)) {
            draw_fish(agent, simulation.effects_for(agent), tick, false);
            draw_fish_feedback(agent, agent.id == simulation.attack_target(), agent.id == state.hover, state.hitboxes);
            if (pursuing_colony(simulation, agent)) {
                const Vector2 nose = draw_position(fish_geometry(agent.pose()).mouth);
                DrawLineEx({nose.x - 5, nose.y - 10}, {nose.x, nose.y - 5}, 2, danger_color);
                DrawLineEx({nose.x, nose.y - 5}, {nose.x + 5, nose.y - 10}, 2, danger_color);
            }
        }
    }
    if (leader) {
        if (simulation.regrouping()) {
            const float radius = leader->body_size * 1.95F;
            DrawRing(draw_position(leader->position), radius - 1.5F, radius, 25, 155, 24, Fade(player_color, 0.56F));
            DrawRing(draw_position(leader->position), radius - 1.5F, radius, 205, 335, 24, Fade(player_color, 0.56F));
        }
        if (state.menu == Menu::playing && state.destination &&
            length_squared(*state.destination - leader->position) > 16.0 * 16.0) {
            const Vector2 marker = draw_position(*state.destination);
            DrawCircleLinesV(marker, 5.0F / camera.zoom, Fade(player_color, 0.60F));
            DrawCircleV(marker, 1.4F / camera.zoom, player_color);
        }
        if (simulation.boosting()) {
            const Vec2 side{-leader->facing.y, leader->facing.x};
            for (float lane : {-0.7F, 0.0F, 0.7F}) {
                const Vec2 start = leader->position +
                    (side * lane - leader->facing * 1.55F) * leader->body_size;
                const Vec2 end = start - leader->facing * (31.0F - std::abs(lane) * 17.0F);
                DrawLineEx(draw_position(start), draw_position(end), 2.4F, Fade(player_color, 0.54F));
            }
        }
        draw_fish(*leader, simulation.effects_for(*leader), tick, true);
        if (simulation.attack_target()) {
            const auto body = fish_geometry(leader->pose());
            const BiteStatus status = simulation.hunt_status();
            const Color color = status == BiteStatus::ready ? player_color :
                status == BiteStatus::cooldown ? caption : status == BiteStatus::low_energy ? danger_color : food_color;
            if (status == BiteStatus::cooldown) {
                const float progress = 1.0F - static_cast<float>(leader->bite_cooldown) /
                    simulation.maximum_bite_cooldown(*leader);
                DrawCircleLinesV(draw_position(body.mouth), body.mouth_radius, Fade(color, 0.38F));
                if (progress > 0.0F) {
                    DrawRing(draw_position(body.mouth), body.mouth_radius - 0.7F,
                             body.mouth_radius, -90, -90 + progress * 360.0F, 20, color);
                }
            } else {
                DrawCircleLinesV(draw_position(body.mouth), body.mouth_radius, color);
            }
        }
        draw_fish_feedback(*leader, false, false, state.hitboxes);
    }
    EndMode2D();
    if (leader && state.menu != Menu::title) {
        draw_hud(*leader);
        float colony_energy = 0.0F;
        for (const Agent& member : world.agents) {
            if (member.colony == player_colony) colony_energy += member.energy;
        }
        DrawText(TextFormat("Colony %zu  /  %.0f avg energy", simulation.population(),
                            colony_energy / simulation.population()), 37, 119, 15, text);
        const char* evolution = simulation.evolution_complete() ? "EVOLVED" :
            TextFormat("EVOLUTION %llu / %llu", static_cast<unsigned long long>(simulation.evolution_points()),
                       static_cast<unsigned long long>(Simulation::evolution_cost));
        DrawText(evolution, 37, 141, 14, caption);
        const auto hurt = std::ranges::find_if(state.feedback, [&](const Feedback& cue) {
            return cue.cue == Cue::hurt && tick - cue.tick < CombatFeedback::lifetime;
        });
        if (hurt != state.feedback.end()) DrawText(hurt->subject == leader->id ? "Leader hit" : "Teammate hit",
                                                   37, 160, 13, danger_color);
        else if (state.picking_prey) DrawText("Click a fish to select prey", 37, 160, 13, food_color);
        else if (simulation.boosting()) DrawText("Burst", 37, 160, 13, player_color);
        else if (leader->energy < Simulation::survival_energy) DrawText("Low energy: find food", 37, 160, 13, danger_color);
        draw_objective(simulation, *leader, state.demo);
    }
    if (state.notice && leader) {
        const auto& zone = zone_parameters(*state.notice);
        DrawRectangleRec(zone_notice_bounds, panel);
        DrawText(zone.name, 232, 476, 21, text);
        DrawText(zone.description, 232, 504, 16, caption);
    }
    if (state.menu == Menu::title) {
        draw_title();
    } else if (state.menu == Menu::demo_picker) {
        DrawRectangle(0, 0, canvas_width, canvas_height, Fade(deep_water, 0.70F));
        DrawRectangleRec(demo_panel, panel);
        DrawText("DEMO / Choose a scene", 192, 95, 27, player_color);
        DrawText("Click a card or press 1-8. Choosing starts a fresh run.", 192, 129, 16, text);
    } else if (state.menu == Menu::extinct) {
        const auto& deaths = simulation.last_deaths();
        const auto starved = std::ranges::count_if(deaths, [](const DeathEvent& death) {
            return death.colony == player_colony && death.cause == DeathCause::starvation;
        });
        const auto colony_deaths = std::ranges::count(deaths, player_colony, &DeathEvent::colony);
        const char* reason = colony_deaths == 0 ? "Your colony is extinct."
            : starved == colony_deaths ? "Your remaining fish ran out of energy."
            : starved == 0 ? "Your remaining fish succumbed to injuries."
                           : "Your remaining fish died from injuries and starvation.";
        draw_run_overlay("Game Over", reason);
        if (state.demo) {
            DrawText("DEMO SCENARIO", 246, 205, 17, caption);
        }
    } else if (state.menu == Menu::restart) {
        draw_run_overlay("Restart this run?", "The current colony and progress will be lost.");
    } else if (state.menu == Menu::paused) {
        draw_run_overlay("Paused", "The ocean, cooldowns and survival timer are frozen.");
    } else if (state.menu == Menu::evolution) {
        draw_evolution();
    }
    draw_buttons(layout(state.menu, simulation, state.picking_prey, state.regroup), state.mouse);
    std::array<Rectangle, 3> context{};
    if (state.message && state.menu != Menu::demo_picker) {
        const int width = MeasureText(state.message, 17) + 30;
        const int y = state.menu == Menu::evolution ? 486 : 404;
        context[2] = {static_cast<float>((canvas_width - width) / 2), static_cast<float>(y),
                      static_cast<float>(width), 30};
    }
    if (state.menu == Menu::playing && leader) {
        const auto* target = simulation.find_agent(simulation.attack_target());
        if (target) {
            const auto at = GetWorldToScreen2D(draw_position(target->position), camera);
            const bool visible = CheckCollisionCircleRec(draw_position(target->position), target->body_size, view);
            if (visible) {
                const BiteStatus status = simulation.hunt_status();
                context[0] = draw_context({at.x, at.y + target->body_size * camera.zoom + 14},
                    TextFormat("%s  /  %.0f HP", species_name(target->species), target->health),
                    bite_hint(status), status == BiteStatus::ready ? player_color : food_color, context);
            } else {
                DrawText("Hunting offscreen", 167, 160, 13, food_color);
            }
        }
        if (const auto* hovered = simulation.find_agent(state.hover); hovered && hovered != target && hovered != leader) {
            const bool danger = pursuing_colony(simulation, *hovered);
            const bool can_hunt = !state.regroup && simulation.can_order_attack(hovered->id);
            const char* relation = hovered->colony == player_colony ? "Your colony" :
                danger ? "Hunting your colony" : can_bite(*hovered, *leader) ? "Can bite you" : "Does not bite you";
            context[1] = draw_context({state.mouse.x + 20, state.mouse.y + 20},
                TextFormat("%s  /  %s", species_name(hovered->species), relation),
                can_hunt ? "Click to hunt" : hovered->colony == player_colony ? "Forages and fights with your colony"
                        : state.regroup ? "Leave regroup to hunt" : "Out of command range",
                danger ? danger_color : caption, context);
        } else if (state.hovered_carcass) {
            const auto remains = std::ranges::find(world.carcasses, state.hovered_carcass, &Carcass::source);
            if (remains != world.carcasses.end()) {
                context[1] = draw_context({state.mouse.x, state.mouse.y + 15},
                    TextFormat("Remains  /  %.1f energy left", remains->energy),
                    scavenge_hint(scavenge_status(*leader, *remains)), food_color, context);
            }
        } else if (state.hovered_plankton) {
            context[1] = draw_context({state.mouse.x, state.mouse.y + 15},
                "Plankton", "Swim through it to eat and grow", food_color, context);
        }
    }
    if (state.message && state.menu != Menu::demo_picker) {
        DrawRectangleRec(context[2], panel);
        DrawText(state.message, static_cast<int>(context[2].x) + 15,
                 static_cast<int>(context[2].y) + 7, 17, player_color);
    }
    if (state.developer_info && state.menu != Menu::title && state.menu != Menu::demo_picker) {
        const auto& config = simulation.execution();
        constexpr int x = 660;
        DrawRectangle(x, 22, 276, 44, panel);
        DrawText(TextFormat("SIM %s  /  %zu workers", backend_names[static_cast<std::size_t>(config.backend)].data(),
                            config.workers), x + 12, 27, 16, text);
        const char* tick = state.last_tick_ms ? TextFormat("%.3f ms/tick", *state.last_tick_ms) : "tick: --";
        DrawText(TextFormat("%d FPS / %zu fish / %s", GetFPS(), world.agents.size(), tick),
                 x + 12, 46, 15, caption);
    }
    if (state.demo_mode && state.menu != Menu::demo_picker) {
        DrawRectangleRec(demo_badge, panel);
        DrawText("DEMO MODE   /   F2 Scenes", 361, 30, 16, player_color);
    }
    if (state.menu == Menu::playing) draw_feedback(state, tick, camera, context);
    EndTextureMode();
    BeginDrawing();
    ClearBackground(deep_water);
    DrawTexturePro(canvas.texture, {0, 0, canvas_width, -canvas_height}, viewport, {}, 0, WHITE);
    EndDrawing();
}

}  // namespace abyss
