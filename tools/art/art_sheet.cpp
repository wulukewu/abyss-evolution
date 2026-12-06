/**
 * @file art_sheet.cpp
 * @brief Offline contact sheets of the creature and scenery artwork through the real drawing code.
 *
 * A developer tool (not part of the game, not run by CTest): it opens a hidden raylib window, draws creatures
 * with CreatureArt::draw() and props with PropArt::draw() into an off-screen target and writes a PNG. It is used
 * to compare the traced vector look with the textured look, small-size renders, animation frame strips and
 * texture/rig alignment overlays. Needs a display (e.g. Xvfb).
 *
 * Usage: abyss_art_sheet MODE OUT.png [options...] [names...]
 *   pairs    vector | textured at --length=PX per species (--shade=, --recolor=, --tint=r,g,b)
 *   small    vector | textured at 30, 50 and 80 px, enlarged 4x (nearest)
 *   anim     --frames=N swim strip and attack (jaw) strip, vector and textured
 *   overlay  texture with the vector silhouette, eye, lure, mouth line and rig capsules drawn over it
 *   school   a cluster of player fish
 *   props    props at --length=PX width, vector | textured (--sway, --tint=r,g,b --amount=a)
 */
#include "art_texture.hpp"
#include "creature_art.hpp"
#include "embedded_assets.hpp"
#include "creature_rig.hpp"
#include "prop_art.hpp"

#include <raylib.h>
#include <rlgl.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace abyss;

namespace {

const char* const species_names[] = {"player", "shoal", "shrimp", "puffer", "shallow_hunter", "lanternfish",
                                     "jellyfish", "squid", "barracuda", "angler", "gulper", "octopus", "leviathan"};
const char* const prop_names[] = {"coral_a", "coral_b", "kelp", "vent", "pillar_a", "pillar_b", "pillar_c", "seabed",
                                  "far_ridge"};
const Color water{10, 22, 34, 255};

std::map<std::string, std::string> options;
std::vector<std::string> names;

float number(const char* key, float fallback) {
    const auto it = options.find(key);
    return it == options.end() ? fallback : std::strtof(it->second.c_str(), nullptr);
}

Color tint_option() {
    int r = 255, g = 80, b = 80;
    if (const auto it = options.find("tint"); it != options.end()) std::sscanf(it->second.c_str(), "%d,%d,%d", &r, &g, &b);
    return {static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b), 255};
}

Species species_of(const std::string& name) {
    for (int i = 0; i < static_cast<int>(Species::count); ++i) {
        if (name == species_names[i]) return static_cast<Species>(i);
    }
    return Species::count;
}

Agent make_agent(Species species, float x, float y, float length, float speed = 0, std::uint32_t id = 3) {
    Agent a{};
    a.id = id;
    a.species = species;
    a.position = {x, y};
    a.facing = {1, 0};
    a.velocity = {speed, 0};
    a.body_size = length / CreatureArt::sprite_width(species);
    return a;
}

/// Draw into an off-screen target and save it as PNG.
template <class Fn>
void sheet(const char* path, int width, int height, Fn&& fn) {
    RenderTexture2D target = LoadRenderTexture(width, height);
    BeginTextureMode(target);
    ClearBackground(water);
    if (options.count("nocull")) rlDisableBackfaceCulling();
    if (options.count("nodepth")) rlDisableDepthTest();
    fn();
    EndTextureMode();
    Image image = LoadImageFromTexture(target.texture);
    ImageFlipVertical(&image);
    ExportImage(image, path);
    UnloadImage(image);
    UnloadRenderTexture(target);
}

std::vector<Species> chosen_species() {
    std::vector<Species> list;
    for (const auto& name : names) {
        if (name == "all") {
            for (int i = 0; i < static_cast<int>(Species::count); ++i) list.push_back(static_cast<Species>(i));
        } else if (const auto species = species_of(name); species != Species::count) {
            list.push_back(species);
        }
    }
    return list;
}

void label(const char* text, int x, int y) { DrawText(text, x, y, 12, {200, 200, 200, 255}); }

void mode_pairs(const char* out) {
    const float length = number("length", 420);
    const auto list = chosen_species();
    const int row = static_cast<int>(length * .95F) + 30;
    sheet(out, static_cast<int>(length) * 2 + 60, row * static_cast<int>(list.size()), [&] {
        CreatureArt::set_pixels_per_unit(1);
        int y = 0;
        for (const auto species : list) {
            for (int textured = 0; textured < 2; ++textured) {
                set_textured_art(textured != 0);
                const float x = 30 + length * .5F + static_cast<float>(textured) * (length + 20);
                auto agent = make_agent(species, x, static_cast<float>(y) + row * .5F, length, number("speed", 0));
                ArtStyle style;
                style.shade = number("shade", 0);
                style.recolor = number("recolor", 0);
                style.color = tint_option();
                style.opacity = number("opacity", 1);
                creature_art().draw(agent, number("time", 1.3F), style);
            }
            label(species_names[static_cast<int>(species)], 4, y + 2);
            y += row;
        }
        set_textured_art(true);
    });
}

void mode_small(const char* out) {
    const auto list = chosen_species();
    constexpr int zoom = 4, sizes[3] = {30, 50, 80};
    const int cell_w = 100 * zoom, cell_h = 72 * zoom;
    // Render 1x into a small target, then enlarge with nearest filtering.
    RenderTexture2D small = LoadRenderTexture(100 * 6, 72 * static_cast<int>(list.size()));
    BeginTextureMode(small);
    ClearBackground(water);
    int y = 0;
    for (const auto species : list) {
        for (int textured = 0; textured < 2; ++textured) {
            set_textured_art(textured != 0);
            for (int k = 0; k < 3; ++k) {
                CreatureArt::set_pixels_per_unit(1);
                auto agent = make_agent(species, static_cast<float>((textured * 3 + k) * 100 + 50), static_cast<float>(y) + 36, static_cast<float>(sizes[k]));
                ArtStyle style;
                style.shade = number("shade", 0);
                style.recolor = number("recolor", 0);
                creature_art().draw(agent, 1.3F, style);
            }
        }
        y += 72;
    }
    EndTextureMode();
    set_textured_art(true);
    SetTextureFilter(small.texture, TEXTURE_FILTER_POINT);
    const int width = 600 * zoom, height = 72 * static_cast<int>(list.size()) * zoom;
    (void)cell_w;
    (void)cell_h;
    sheet(out, width, height, [&] {
        DrawTexturePro(small.texture, {0, 0, 600, -static_cast<float>(72 * list.size())}, {0, 0, static_cast<float>(width), static_cast<float>(height)}, {}, 0, WHITE);
        for (std::size_t i = 0; i < list.size(); ++i) label(species_names[static_cast<int>(list[i])], 4, static_cast<int>(i) * 72 * zoom + 2);
        label("vector 30 | 50 | 80 px          textured 30 | 50 | 80 px", 4, height - 16);
    });
    UnloadRenderTexture(small);
}

void mode_anim(const char* out) {
    const int frames = static_cast<int>(number("frames", 6));
    const float length = number("length", 240);
    const auto list = chosen_species();
    const int cell = static_cast<int>(length * 1.3F);
    const int row = static_cast<int>(length * 1.2F);
    sheet(out, cell * frames, row * 4 * static_cast<int>(list.size()), [&] {
        CreatureArt::set_pixels_per_unit(1);
        int y = 0;
        for (const auto species : list) {
            for (int strip = 0; strip < 4; ++strip) {  // vector swim, textured swim, vector attack, textured attack
                set_textured_art(strip % 2 == 1);
                for (int f = 0; f < frames; ++f) {
                    auto agent = make_agent(species, static_cast<float>(f * cell) + cell * .5F, static_cast<float>(y) + row * .5F,
                                            length, 190);
                    float time = .5F + static_cast<float>(f) * .11F;
                    if (strip >= 2) {
                        // Windup to lunge to recovery over the frames.
                        const float p = static_cast<float>(f) / static_cast<float>(std::max(1, frames - 1));
                        agent.velocity = {0, 0};
                        time = 1.0F;
                        if (p < .4F) {
                            agent.attack.phase = AttackPhase::windup;
                            agent.attack.ticks = static_cast<unsigned>((1 - p / .4F) * 30);
                        } else if (p < .8F) {
                            agent.attack.phase = AttackPhase::lunge;
                            agent.attack.ticks = static_cast<unsigned>((1 - (p - .4F) / .4F) * Simulation::lunge_ticks);
                        } else {
                            agent.attack.phase = AttackPhase::recovery;
                            agent.attack.ticks = static_cast<unsigned>((1 - (p - .8F) / .2F) * Simulation::lunge_recovery);
                        }
                    }
                    ArtStyle style;
                    creature_art().draw(agent, time, style);
                }
                y += row;
            }
            label(species_names[static_cast<int>(species)], 4, y - 4 * row + 2);
        }
        set_textured_art(true);
    });
}

void mode_overlay(const char* out) {
    const float length = number("length", 700);
    const auto list = chosen_species();
    const int row = static_cast<int>(length * .75F) + 20;
    sheet(out, static_cast<int>(length) + 60, row * static_cast<int>(list.size()), [&] {
        CreatureArt::set_pixels_per_unit(1);
        set_textured_art(true);
        int y = 0;
        for (const auto species : list) {
            auto agent = make_agent(species, 30 + length * .5F, static_cast<float>(y) + row * .5F, length);
            const float size = agent.body_size;
            const auto at = [&](Vector2 sprite) {
                const auto b = CreatureArt::body_point(species, sprite);
                return Vector2{agent.position.x + b.x * size, agent.position.y + b.y * size};
            };
            ArtStyle style;
            creature_art().draw(agent, 0, style);
            ArtStyle flat;
            flat.paint = Paint::flat;
            flat.color = {255, 0, 90, 70};
            creature_art().draw(agent, 0, flat);
            const auto regions = CreatureRig::regions(species);
            for (const auto& fin : regions.fins) {
                const auto a = at({fin.ax, fin.ay}), t = at({fin.tx, fin.ty});
                DrawLineV(a, t, {255, 230, 0, 255});
                DrawCircleLinesV(a, fin.radius * size * CreatureArt::sprite_width(species), {255, 230, 0, 160});
                DrawCircleLinesV(t, fin.radius * size * CreatureArt::sprite_width(species), {255, 230, 0, 160});
            }
            if (regions.mouth_line) {
                const auto& m = *regions.mouth_line;
                DrawLineEx(at({m[0], m[1]}), at({m[2], m[3]}), 2, {0, 255, 255, 255});
                DrawCircleV(at({m[0], m[1]}), 4, {0, 255, 255, 255});
            }
            if (regions.lure_pivot) DrawCircleV(at(*regions.lure_pivot), 4, {255, 120, 0, 255});
            if (regions.lure_bulb) DrawCircleLinesV(at(*regions.lure_bulb), 8, {255, 120, 0, 255});
            if (const auto eye = creature_art().eye(agent)) DrawCircleLinesV(*eye, 7, {80, 255, 80, 255});
            if (const auto lure = creature_art().lure(agent, 0)) DrawCircleLinesV(*lure, 12, {255, 0, 255, 255});
            label(species_names[static_cast<int>(species)], 4, y + 2);
            y += row;
        }
    });
}

void mode_school(const char* out) {
    const float length = number("length", 150);
    sheet(out, 1400, 800, [&] {
        CreatureArt::set_pixels_per_unit(1);
        for (int textured = 0; textured < 2; ++textured) {
            set_textured_art(textured != 0);
            for (int i = 0; i < 14; ++i) {
                const float a = static_cast<float>(i) * 2.399F;
                const float r = 40 + 14.0F * static_cast<float>(i);
                auto agent = make_agent(Species::player, 350 + static_cast<float>(textured) * 700 + std::cos(a) * r * 1.4F,
                                        380 + std::sin(a) * r * .8F, length, 120, static_cast<std::uint32_t>(i + 1));
                agent.facing = {std::cos(a * .3F), std::sin(a * .3F) * .5F};
                if (i % 3 == 0) agent.facing.x = -agent.facing.x;
                ArtStyle style;
                style.shade = number("shade", 0);
                style.recolor = number("recolor", 0);
                creature_art().draw(agent, 1.0F + static_cast<float>(i) * .13F, style);
            }
        }
        set_textured_art(true);
    });
}

void mode_props(const char* out) {
    const float width = number("length", 300);
    int count = 0;
    for (const char* name : prop_names) {
        for (const auto& wanted : names) count += wanted == name || wanted == "all";
    }
    const int cell = static_cast<int>(width * 1.2F);
    sheet(out, cell * 2, static_cast<int>(width * 2.6F) * std::max(1, count), [&] {
        int y = 0;
        for (int p = 0; p < static_cast<int>(Prop::count); ++p) {
            bool wanted = false;
            for (const auto& n : names) wanted = wanted || n == prop_names[p] || n == "all";
            if (!wanted) continue;
            const auto prop = static_cast<Prop>(p);
            const float height = prop_art().aspect(prop) * width;
            for (int textured = 0; textured < 2; ++textured) {
                set_textured_art(textured != 0);
                PropStyle style;
                style.tint = tint_option();
                style.tint_amount = number("amount", 0);
                style.silhouette = number("silhouette", 0) > 0;
                style.sway = number("sway", 0);
                style.time = 1.0F;
                prop_art().draw(prop, {static_cast<float>(textured * cell) + cell * .5F, static_cast<float>(y) + height + 10}, width, style);
            }
            label(prop_names[p], 4, y + 2);
            y += static_cast<int>(height) + 20;
        }
        set_textured_art(true);
    });
}

/// Frame time of a busy scene, vector vs textured, plus triangle counts per species.
void mode_bench(const char* out) {
    (void)out;
    struct Group { Species species; int count; float length; };
    const std::vector<std::pair<const char*, std::vector<Group>>> scenes = {
        {"twilight swarm (400 fish, 30-90 px)", {{Species::shoal, 160, 40}, {Species::player, 90, 50}, {Species::shallow_hunter, 60, 80},
                                                  {Species::lanternfish, 60, 45}, {Species::barracuda, 30, 90}}},
        {"leviathan battle (1 x 380 px + 60 school fish)", {{Species::leviathan, 1, 380}, {Species::player, 60, 70}}},
        {"deep mix (jelly, squid, angler, gulper)", {{Species::jellyfish, 20, 110}, {Species::squid, 20, 100}, {Species::angler, 10, 150}, {Species::gulper, 10, 160}}},
    };
    const int frames = static_cast<int>(number("frames", 40));
    RenderTexture2D target = LoadRenderTexture(960, 600);
    for (const auto& [name, groups] : scenes) {
        for (int textured = 0; textured < 2; ++textured) {
            set_textured_art(textured != 0);
            CreatureArt::set_pixels_per_unit(1);
            std::size_t triangles = 0;
            double total = 0;
            for (int f = 0; f < frames + 2; ++f) {
                const double start = GetTime();
                BeginTextureMode(target);
                ClearBackground(water);
                std::uint32_t id = 1;
                for (const auto& g : groups) {
                    for (int i = 0; i < g.count; ++i, ++id) {
                        const float x = 80 + static_cast<float>((id * 97) % 800), y = 80 + static_cast<float>((id * 61) % 440);
                        auto agent = make_agent(g.species, x, y, g.length, 120, id);
                        agent.facing = (id % 2) ? Vec2{1, 0} : Vec2{-1, 0};
                        ArtStyle style;
                        creature_art().draw(agent, static_cast<float>(f) * .05F, style);
                        if (f == 0) {
                            const float px = g.length;
                            triangles += creature_art().triangle_count(g.species, textured != 0, textured ? (px < 110 ? 0 : px < 320 ? 1 : 2) : (px < 80 ? 1 : 0));
                        }
                    }
                }
                EndTextureMode();
                rlDrawRenderBatchActive();
                if (f >= 2) total += GetTime() - start;
            }
            std::printf("%-52s %-9s %5zu triangles/frame  %7.2f ms/frame (rough, software GL)\n", name, textured ? "textured" : "vector", triangles,
                        total / frames * 1000);
        }
    }
    set_textured_art(true);
    std::printf("\nper species triangles: vector full / vector lite / textured coarse / medium / fine\n");
    for (int s = 0; s < static_cast<int>(Species::count); ++s) {
        const auto sp = static_cast<Species>(s);
        std::printf("  %-15s %5zu %5zu %5zu %5zu %5zu\n", species_names[s], creature_art().triangle_count(sp, false, 0), creature_art().triangle_count(sp, false, 1),
                    creature_art().triangle_count(sp, true, 0), creature_art().triangle_count(sp, true, 1), creature_art().triangle_count(sp, true, 2));
    }
    UnloadRenderTexture(target);
}

void mode_texview(const char* out) {
    auto texture = load_art_texture(assets::abyss_tex_leviathan());
    sheet(out, 1100, 700, [&] {
        ClearBackground({255, 0, 255, 255});
        Texture2D t{texture->color.id(), texture->width, texture->height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        DrawTexturePro(t, {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)}, {10, 10, 1024, 606}, {}, 0, WHITE);
    });
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fputs("usage: abyss_art_sheet pairs|small|anim|overlay|school|props OUT.png [--key=value] [names|all]\n", stderr);
        return 2;
    }
    const std::string mode = argv[1];
    for (int i = 3; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.rfind("--", 0) == 0) {
            const auto eq = arg.find('=');
            options[arg.substr(2, eq == std::string::npos ? std::string::npos : eq - 2)] = eq == std::string::npos ? "1" : arg.substr(eq + 1);
        } else {
            names.push_back(arg);
        }
    }
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(640, 480, "art sheet");
    int status = 0;
    if (mode == "pairs") mode_pairs(argv[2]);
    else if (mode == "small") mode_small(argv[2]);
    else if (mode == "anim") mode_anim(argv[2]);
    else if (mode == "overlay") mode_overlay(argv[2]);
    else if (mode == "school") mode_school(argv[2]);
    else if (mode == "bench") mode_bench(argv[2]);
    else if (mode == "texview") mode_texview(argv[2]);
    else if (mode == "props") mode_props(argv[2]);
    else status = 2;
    CloseWindow();
    return status;
}
