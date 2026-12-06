#include "ui.hpp"
#include "demo.hpp"

#include "creatures.hpp"
#include "embedded_assets.hpp"

#include <algorithm>
#include <cstdio>
#include <span>
#include <cmath>
#include <stdexcept>

namespace abyss {
namespace {

constexpr Color green = ui_palette::mint;
constexpr Color violet = ui_palette::accent;
constexpr Color muted = interface_muted;
constexpr Rectangle back_button{760, 32, 144, 37};
constexpr Rectangle pause_button{12, 8, 36, 32};
constexpr std::array zone_colors{Color{112, 200, 196, 255}, Color{128, 164, 214, 255}, violet};

void eyebrow(const UiFont& font, const char* value, float x, float y, Color tint = muted) {
    font.text(value, x, y, 12, tint, 1.55F);
}

void field_header(const UiFont& font, const char* section, const char* title) {
    eyebrow(font, section, 56, 34, green);
    font.text(title, 53, 51, 39);
    DrawLineEx({56, 105}, {904, 105}, 1, Fade(muted, .30F));
}

void specimen(Species species, float x, float y, float size, float time, Color tint,
              FoodRelation relation = FoodRelation::swallow) {
    const Agent sample{static_cast<AgentId>(species) + 17, species, {x, y}, {72, 0}, size};
    draw_relation(sample, relation, time);
    draw_creature(sample, time, tint);
}

void draw_title(const UiFont& font, float time, const char* audio_status) {
    DrawCircleGradient(691, 283, 305, Color{10, 38, 50, 200}, Fade(interface_ink, 0));
    const Vector2 center{685, 282};
    for (const int radius : {101, 145, 190, 219}) {
        DrawRing(center, radius, radius + 1.0F, 0, 360, 96, Fade(violet, .13F));
    }
    DrawLineEx({466, 282}, {904, 282}, 1, Fade(violet, .16F));
    DrawLineEx({685, 63}, {685, 501}, 1, Fade(violet, .16F));
    DrawRing(center, 189, 191, 210, 284, 24, Fade(violet, .53F));
    DrawRing(center, 218, 220, 28, 74, 20, Fade(violet, .49F));
    const float tide = 5 * std::sin(time * .8F);
    specimen(Species::leviathan, 720, 281 + tide, 83, time, Color{128, 150, 196, 255});
    specimen(Species::player, 836, 231, 10, time, green);
    specimen(Species::player, 859, 249, 8, time, green);
    specimen(Species::player, 818, 250, 7, time, green);
    eyebrow(font, "LEVIATHAN", 645, 474, violet);
    font.text("Midnight Zone", 633, 493, 15, muted);

    eyebrow(font, "ABYSS: EVOLUTION", 55, 44, green);
    font.text("ABYSS", 46, 96, 92, interface_text, -1.7F);
    font.text("E V O L U T I O N", 56, 204, 26, violet);
    font.text("Lead a school into the deep.", 57, 257, 21);
    font.text("Feed, evolve and take on the Leviathan.", 57, 288, 16, muted);
    DrawLineEx({56, 537}, {904, 537}, 1, Fade(muted, .28F));
    eyebrow(font, "M  /  AUDIO", 56, 552);
    font.text(audio_status, 180, 550, 15, violet);
}

void draw_guide(const UiFont& font, float time) {
    field_header(font, "FIELD GUIDE", "How to play");
    constexpr std::array<Rectangle, 4> cards{{
        {56, 124, 414, 186}, {490, 124, 414, 186}, {56, 326, 414, 186}, {490, 326, 414, 186},
    }};
    constexpr std::array titles{"Swim together", "Read the food chain", "Feed and evolve", "Take on the Leviathan"};
    constexpr std::array notes{
        "Hold left click or Space to sprint. Release to rearm.\nHold right click or use Tab to spread.",
        "Green: swallow. Yellow: gang up. Red: flee.\nDodge the dashed warning before a lunge.",
        "Meals refill stamina and grow your school.\nChain 15 meals for free sprints in Frenzy.",
        "Dive to the bottom of the Midnight Zone.\nGrow big enough to defeat it together.",
    };
    for (std::size_t i = 0; i < cards.size(); ++i) {
        const auto card = cards[i];
        draw_panel(card);
        eyebrow(font, TextFormat("0%zu", i + 1), card.x + 18, card.y + 15, violet);
        font.text(titles[i], card.x + 18, card.y + 92, 24);
        font.text(notes[i], card.x + 18, card.y + 128, 16, muted);
    }
    for (int i = 0; i < 3; ++i) {
        specimen(Species::player, 167 + 25 * i, 174 + (i % 2) * 18, 10, time, green);
    }
    DrawLineEx({250, 180}, {301, 180}, 1.5F, muted);
    DrawRing({318, 180}, 10, 11.4F, 0, 360, 24, green);
    DrawCircleV({318, 180}, 2, green);
    specimen(Species::shoal, 613, 180, 12, time, prey_light);
    specimen(Species::puffer, 692, 180, 15, time, swarm_light, FoodRelation::swarm);
    specimen(Species::shallow_hunter, 776, 180, 19, time, danger_light, FoodRelation::danger);
    draw_meter({155, 374, 153, 5}, .67F, green);
    draw_meter({155, 390, 153, 5}, .84F, violet);
    DrawRing({334, 386}, 9, 10.6F, 0, 360, 24, violet);
    DrawLineEx({330, 386}, {338, 386}, 1.5F, violet);
    DrawLineEx({334, 382}, {334, 390}, 1.5F, violet);
    specimen(Species::leviathan, 728, 384, 32, time, violet);
}

struct Credit { const char* title; const char* author; const char* source = "OpenGameArt"; };
constexpr std::array music_credits{
    Credit{"Aquaria", "cynicmusic"},
    Credit{"Dark Fog", "Kevin MacLeod", "Incompetech"},
    Credit{"Ancient caverns", "congusbongus"},
    Credit{"Last One Standing (6low)", "Centurion_of_war"},
};
constexpr std::array effect_credits{
    Credit{"bubbles 'pop'", "farfadet46"},
    Credit{"Low Thud", "Qvantor", "Freesound"},
    Credit{"Shine Chime", "Qvantor", "Freesound"},
    Credit{"CC0 Deep Monster Roar", "trazzz123"},
    Credit{"bubble bursting", "florianreichelt", "Freesound"},
    Credit{"health_restore", "Spring Spring"},
    Credit{"Win Jingle", "Fupi"},
    Credit{"Lose Game Short Music Clip", "Robin Lamb"},
};

void draw_credits(const UiFont& font) {
    field_header(font, "PRODUCTION NOTES", "Credits");
    const auto column = [&](const auto& items, const char* name, float x, bool music) {
        draw_panel({x, 124, 414, music ? 182.0F : 312.0F});
        eyebrow(font, name, x + 17, 137, violet);
        for (std::size_t i = 0; i < items.size(); ++i) {
            const float y = 164 + 32 * i;
            const char* license = music && i == 1 ? "CC BY 4.0" : "CC0";
            font.text(items[i].title, x + 17, y - 2, 15);
            font.text(items[i].source, x + 17, y + 12, 11, muted);
            font.text(items[i].author, x + 235, y + 2, 13, muted);
            font.text(license, x + 398 - font.width(license, 12), y + 2, 12, muted);
            DrawLineEx({x + 17, y + 26}, {x + 397, y + 26}, 1, Fade(muted, .16F));
        }
    };
    column(music_credits, "MUSIC", 56, true);
    column(effect_credits, "SOUND EFFECTS", 490, false);
    draw_panel({56, 320, 414, 116});
    eyebrow(font, "TYPEFACE", 73, 336, violet);
    font.text("Inter", 73, 361, 24);
    font.text("The Inter Project Authors  /  SIL OFL 1.1", 73, 391, 15, muted);
    font.text("Google Fonts", 73, 410, 11, muted);
    draw_panel({56, 450, 848, 79});
    font.text("\"Dark Fog\" Kevin MacLeod (incompetech.com) Licensed under Creative Commons:", 73, 464, 16);
    font.text("By Attribution 4.0 License http://creativecommons.org/licenses/by/4.0/", 73, 489, 16, muted);
    font.text("Source links and full asset references: docs/REFERENCES.md", 56, 549, 14, muted);
}

void draw_atlas(const UiFont& font, float time) {
    field_header(font, "FIELD GUIDE", "Species atlas");
    for (int row = 0; row < 3; ++row) {
        const float y = 128 + row * 137;
        const auto tint = zone_colors[row];
        eyebrow(font, zone_parameters(static_cast<Zone>(row)).name, 56, y, tint);
        for (int col = 0; col < 4; ++col) {
            const float x = 56 + col * 214;
            const auto kind = static_cast<Species>(1 + col + row * 4);
            draw_panel({x, y + 20, 205, 103});
            specimen(kind, x + 105, y + 56, 22 + col * 1.7F, time, tint);
            font.text(species_parameters(kind).name, x + 12, y + 95, 17);
        }
    }
    font.text("Silhouettes shown at similar scale for comparison.", 56, 550, 14, muted);
}

/// Draw a filled triangle regardless of the winding order of its corners.
void triangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
    const float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0) std::swap(b, c);  // raylib wants the corners wound this way in y-down space
    DrawTriangle(a, b, c, color);
}

Icon trait_icon(Upgrade trait) {
    switch (trait) {
    case Upgrade::swift_fins: return Icon::speed;
    case Upgrade::fertile: return Icon::breed;
    case Upgrade::glow_eyes: return Icon::eye;
    case Upgrade::tight_school: return Icon::bite;
    case Upgrade::burst: return Icon::flame;
    }
    return Icon::speed;
}

/// Plain-language card text per trait: a name that says what changes and a line that says when
/// it helps. The multipliers mirror Simulation::choose_upgrade (src/evolution.cpp); keep them in
/// sync when balance changes.
struct TraitText { const char* name; const char* helps; };
constexpr std::array trait_text{
    TraitText{"Faster Swimming", "Escape lunges and chase down prey"},
    TraitText{"More Fish", "New fish are born sooner"},
    TraitText{"Wider View", "See farther; more light in the deep"},
    TraitText{"Sharper Teeth", "Gang up on big fish and the Leviathan"},
    TraitText{"Longer Frenzy", "More Frenzy time, more stamina"},
};

/// "Now -> after" line for a trait card, from the school's current stacked effects.
std::array<char, 40> trait_effect(Upgrade upgrade, const EvolutionEffects& now) {
    std::array<char, 40> text{};
    const auto percent = [&](const char* label, float value, float factor) {
        std::snprintf(text.data(), text.size(), "%s %.0f%% -> %.0f%%", label, value * 100, value * factor * 100);
    };
    switch (upgrade) {
    case Upgrade::swift_fins: percent("Speed", now.speed, 1.12F); break;
    case Upgrade::fertile: percent("Births", now.breeding_gain, 1.25F); break;
    case Upgrade::glow_eyes: percent("View", now.perception, 1.20F); break;
    case Upgrade::tight_school: percent("Bite on big", now.counter_damage, 1.30F); break;
    case Upgrade::burst: {
        const float seconds = static_cast<float>(Simulation::frenzy_duration + now.frenzy_bonus) / 60.0F;
        std::snprintf(text.data(), text.size(), "Frenzy %.1f s -> %.1f s", seconds, seconds + 1.5F);
        break;
    }
    }
    return text;
}

/// The one offered trait that best fits the moment, by simple readable rules: a thin school wants
/// more fish, the endgame wants sharper teeth, the dark deep wants a wider view, otherwise speed.
std::optional<Upgrade> suggested_trait(const Simulation& simulation, std::span<const Upgrade> offers) {
    const auto offered = [&](Upgrade upgrade) { return std::ranges::find(offers, upgrade) != offers.end(); };
    const auto zone = zone_at(simulation.world().depth_at(simulation.school_center()));
    std::array<std::optional<Upgrade>, 4> rules{};
    if (simulation.population() * 2 < simulation.school_capacity()) rules[0] = Upgrade::fertile;
    if (simulation.level() + 1 >= Simulation::max_level) rules[1] = Upgrade::tight_school;
    if (zone == Zone::midnight) rules[2] = Upgrade::glow_eyes;
    rules[3] = Upgrade::swift_fins;
    for (const auto rule : rules) {
        if (rule && offered(*rule)) return rule;
    }
    return std::nullopt;
}

}  // namespace

const char* trait_name(Upgrade trait) noexcept { return trait_text[static_cast<std::size_t>(trait)].name; }
Icon trait_pictogram(Upgrade trait) noexcept { return trait_icon(trait); }

std::array<char, 40> trait_total(Upgrade trait, const EvolutionEffects& now) {
    std::array<char, 40> text{};
    switch (trait) {
    case Upgrade::swift_fins: std::snprintf(text.data(), text.size(), "Speed %.0f%%", now.speed * 100); break;
    case Upgrade::fertile: std::snprintf(text.data(), text.size(), "Births %.0f%%", now.breeding_gain * 100); break;
    case Upgrade::glow_eyes: std::snprintf(text.data(), text.size(), "View %.0f%%", now.perception * 100); break;
    case Upgrade::tight_school:
        std::snprintf(text.data(), text.size(), "Bite on big %.0f%%", now.counter_damage * 100);
        break;
    case Upgrade::burst:
        std::snprintf(text.data(), text.size(), "Frenzy %.1f s",
                      static_cast<float>(Simulation::frenzy_duration + now.frenzy_bonus) / 60.0F);
        break;
    }
    return text;
}

void draw_icon(Icon icon, Vector2 c, float r, Color color) {
    const float w = std::max(1.4F, r * .16F);
    const auto at = [&](float x, float y) { return Vector2{c.x + x * r, c.y + y * r}; };
    const auto line = [&](float x1, float y1, float x2, float y2) { DrawLineEx(at(x1, y1), at(x2, y2), w, color); };
    switch (icon) {
    case Icon::fish:
        DrawEllipse(static_cast<int>(c.x - r * .12F), static_cast<int>(c.y), r * .72F, r * .46F, color);
        triangle(at(.45F, 0), at(1, -.5F), at(1, .5F), color);
        break;
    case Icon::level:  // upward chevrons: growing up
        line(-.7F, .15F, 0, -.55F);
        line(0, -.55F, .7F, .15F);
        line(-.7F, .85F, 0, .15F);
        line(0, .15F, .7F, .85F);
        break;
    case Icon::bolt:
        triangle(at(.15F, -1), at(-.55F, .15F), at(.1F, .15F), color);
        triangle(at(-.15F, 1), at(.55F, -.15F), at(-.1F, -.15F), color);
        break;
    case Icon::sun:
        DrawCircleV(c, r * .45F, color);
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * 0.7853982F;
            line(.68F * std::cos(a), .68F * std::sin(a), .98F * std::cos(a), .98F * std::sin(a));
        }
        break;
    case Icon::twilight:  // half sun over the horizon
        DrawCircleSector(at(0, .35F), r * .62F, 180, 360, 20, color);
        line(-1, .35F, 1, .35F);
        line(-.6F, .75F, .6F, .75F);
        break;
    case Icon::moon:
        DrawCircleV(c, r * .78F, color);
        DrawCircleV(at(.42F, -.2F), r * .66F, ui_palette::panel);
        break;
    case Icon::spread:  // dots moving outwards
        for (const auto& p : {Vector2{-.7F, -.4F}, Vector2{.7F, -.4F}, Vector2{0, .75F}}) {
            DrawCircleV(at(p.x, p.y), r * .26F, color);
        }
        break;
    case Icon::kelp:  // leaf
        triangle(at(0, -1), at(-.55F, .1F), at(.55F, .1F), color);
        triangle(at(-.55F, .1F), at(.55F, .1F), at(0, .75F), color);
        line(0, .75F, 0, 1);
        break;
    case Icon::flame:
        DrawCircleV(at(0, .3F), r * .55F, color);
        triangle(at(.04F, -1), at(-.52F, .2F), at(.5F, .2F), color);
        break;
    case Icon::pause:
        DrawRectangleRounded({c.x - r * .62F, c.y - r * .7F, r * .4F, r * 1.4F}, .3F, 4, color);
        DrawRectangleRounded({c.x + r * .22F, c.y - r * .7F, r * .4F, r * 1.4F}, .3F, 4, color);
        break;
    case Icon::speed:  // forward chevrons
        for (const float x : {-.85F, -.2F, .45F}) {
            line(x, -.6F, x + .5F, 0);
            line(x + .5F, 0, x, .6F);
        }
        break;
    case Icon::breed:  // fish with a plus
        DrawEllipse(static_cast<int>(c.x - r * .3F), static_cast<int>(c.y + r * .2F), r * .6F, r * .38F, color);
        triangle(at(.1F, .2F), at(.55F, -.12F), at(.55F, .52F), color);
        line(.55F, -.95F, .55F, -.35F);
        line(.25F, -.65F, .85F, -.65F);
        break;
    case Icon::eye:
        DrawRing(c, r * .38F, r * .38F + w, 0, 360, 24, color);
        DrawCircleV(c, r * .22F, color);
        line(-1, 0, -.4F, -.55F);
        line(-.4F, -.55F, .4F, -.55F);
        line(.4F, -.55F, 1, 0);
        line(-1, 0, -.4F, .55F);
        line(-.4F, .55F, .4F, .55F);
        line(.4F, .55F, 1, 0);
        break;
    case Icon::clock:
        DrawRing(c, r * .86F, r * .86F + w, 0, 360, 28, color);
        line(0, 0, 0, -.55F);
        line(0, 0, .42F, .2F);
        break;
    case Icon::bite:  // jaw teeth
        for (const float x : {-.75F, -.25F, .25F, .75F}) {
            triangle(at(x - .25F, -.8F), at(x + .25F, -.8F), at(x, -.1F), color);
            triangle(at(x - .25F, .8F), at(x + .25F, .8F), at(x, .1F), color);
        }
        break;
    }
}

UiFont::UiFont() {
    std::array<int, 95> ascii{};
    for (int i = 0; i < static_cast<int>(ascii.size()); ++i) ascii[i] = 32 + i;
    const auto load_atlas = [&](int size) {
        Font font{};
        font.baseSize = size;
        font.glyphCount = static_cast<int>(ascii.size());
        font.glyphPadding = 4;
        const auto bytes = assets::abyss_font();
        font.glyphs = LoadFontData(bytes.data(), static_cast<int>(bytes.size()), size,
                                   ascii.data(), font.glyphCount, FONT_DEFAULT);
        if (!font.glyphs) return font;
        const auto image = GenImageFontAtlas(font.glyphs, &font.recs, font.glyphCount,
                                             size, font.glyphPadding, 1);
        if (IsImageValid(image)) {
            font.texture = LoadTextureFromImage(image);
            UnloadImage(image);
        }
        if (IsTextureValid(font.texture)) {
            GenTextureMipmaps(&font.texture);
            SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
        }
        return font;
    };
    body_ = load_atlas(128);
    display_ = load_atlas(320);
    if (!IsTextureValid(body_.texture) || !IsTextureValid(display_.texture)) {
        UnloadFont(body_);
        UnloadFont(display_);
        throw std::runtime_error("Cannot load the embedded Inter font");
    }
}

UiFont::~UiFont() {
    UnloadFont(display_);
    UnloadFont(body_);
}

void UiFont::text(const char* value, float x, float y, float size, Color color, float spacing) const {
    DrawTextEx(atlas(size), value, {x, y}, size, spacing, color);
}

float UiFont::width(const char* value, float size, float spacing) const {
    return MeasureTextEx(atlas(size), value, size, spacing).x;
}

const Button* UiLayout::hovered(Vector2 mouse) const noexcept {
    for (std::size_t index = 0; index < count; ++index) {
        if (CheckCollisionPointRec(mouse, buttons[index].bounds)) return &buttons[index];
    }
    return nullptr;
}

bool is_front_page(Menu menu) noexcept {
    return menu == Menu::title || menu == Menu::guide || menu == Menu::credits || menu == Menu::atlas;
}

UiLayout layout(Menu menu, const Simulation& simulation) {
    UiLayout result;
    const auto add = [&](Rectangle rect, UiAction action, const char* label,
                         std::optional<Upgrade> upgrade = std::nullopt) {
        result.buttons[result.count++] = {rect, action, label, upgrade};
    };
    switch (menu) {
    case Menu::title:
        add({56, 350, 344, 48}, UiAction::start, "Start game");
        add({56, 410, 166, 37}, UiAction::guide, "How to play");
        add({234, 410, 166, 37}, UiAction::credits, "Credits");
        add({56, 458, 166, 35}, UiAction::fullscreen,
            IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Windowed" : "Fullscreen");
        add({234, 458, 166, 35}, UiAction::quit, "Quit");
        break;
    case Menu::guide:
        add({56, 535, 169, 36}, UiAction::atlas, "Species atlas");
        [[fallthrough]];
    case Menu::credits:
    case Menu::atlas:
        add(back_button, UiAction::back, menu == Menu::atlas ? "How to play" : "Main menu");
        break;
    case Menu::playing:
        add(pause_button, UiAction::pause, "Pause");
        break;
    case Menu::evolving: break;
    case Menu::evolution: {
        constexpr std::array choices{UiAction::choice1, UiAction::choice2, UiAction::choice3};
        const auto offers = simulation.evolution_options();
        const auto suggestion = suggested_trait(simulation, offers);
        for (std::size_t index = 0; index < offers.size(); ++index) {
            add({96.0F + static_cast<float>(index) * 261.0F, 394, 246, 116}, choices[index],
                trait_text[static_cast<std::size_t>(offers[index])].name, offers[index]);
            auto& card = result.buttons[result.count - 1];
            card.effect = trait_effect(offers[index], simulation.effects());
            card.suggested = suggestion == offers[index];
        }
        break;
    }
    case Menu::paused:
        add({84, 132, 190, 42}, UiAction::resume, "Resume");
        add({84, 184, 190, 38}, UiAction::restart, "Restart");
        add({84, 232, 190, 38}, UiAction::quit, "Quit");
        add({320, 56, 118, 34}, UiAction::tab_overview, "Overview");
        add({446, 56, 118, 34}, UiAction::tab_settings, "Settings");
        break;
    case Menu::victory:
        add({84, 240, 190, 42}, UiAction::resume, "Continue");
        add({84, 292, 190, 38}, UiAction::restart, "Restart");
        add({84, 340, 190, 38}, UiAction::quit, "Quit");
        break;
    case Menu::restart:
        add({244, 328, 190, 38}, UiAction::confirm, "Restart run");
        add({450, 328, 145, 38}, UiAction::cancel, "Cancel");
        break;
    case Menu::extinct:
        add({84, 240, 190, 42}, UiAction::confirm, "Restart");
        add({84, 292, 190, 38}, UiAction::quit, "Quit");
        break;
    case Menu::demo:
        for (std::size_t i = 0; i < demo_scene_names.size(); ++i) {
            add({277, 202 + static_cast<float>(i) * 48, 406, 39},
                static_cast<UiAction>(static_cast<unsigned>(UiAction::demo_opening) + i), demo_scene_names[i]);
        }
        break;
    }
    return result;
}

void draw_panel(Rectangle bounds, Color fill, Color rim) {
    DrawRectangleRounded(bounds, .13F, 6, fill);
    DrawRectangleRoundedLinesEx(bounds, .13F, 6, 1, rim);
}

void draw_meter(Rectangle bounds, float amount, Color color) {
    DrawRectangleRounded(bounds, 1, 5, ui_palette::track);
    bounds.width *= std::clamp(amount, 0.0F, 1.0F);
    if (bounds.width > 0) DrawRectangleRounded(bounds, 1, 5, color);
}

void draw_buttons(const UiFont& font, const UiLayout& controls, Vector2 mouse) {
    const auto* hovered = controls.hovered(mouse);
    for (std::size_t i = 0; i < controls.count; ++i) {
        const auto& button = controls.buttons[i];
        const bool highlight = &button == hovered;
        if (button.action == UiAction::tab_overview || button.action == UiAction::tab_settings) continue;
        const bool primary = button.action == UiAction::start;
        const auto r = button.bounds;
        if (button.action == UiAction::pause) {
            // In-game corner button: same effect as Esc, with an "Esc" hint on hover.
            draw_panel(r, highlight ? ui_palette::hover : interface_panel, highlight ? green : ui_palette::edge);
            draw_icon(Icon::pause, {r.x + r.width * .5F, r.y + r.height * .5F}, 9,
                      highlight ? interface_text : muted);
            if (highlight) {
                const float tip = font.width("Esc", 13) + 14;
                draw_panel({r.x + r.width + 6, r.y + 5, tip, 22});
                font.text("Esc", r.x + r.width + 13, r.y + 8, 13, muted);
            }
            continue;
        }
        const Color fill = primary ? ColorLerp(green, ui_palette::text, highlight ? .25F : 0.0F)
            : highlight ? ui_palette::hover : interface_panel;
        draw_panel(r, fill, highlight || primary ? green : ui_palette::edge);
        if (button.upgrade) {
            const auto& text = trait_text[static_cast<std::size_t>(*button.upgrade)];
            DrawCircleV({r.x + 37, r.y + 36}, 25, Fade(violet, .13F));
            draw_icon(trait_icon(*button.upgrade), {r.x + 37, r.y + 36}, 15, violet);
            if (button.suggested) {
                // A gold "Suggested" tag: the plainest pick for the school's current situation.
                const float tag = font.width("Suggested", 12) + 14;
                draw_panel({r.x + r.width - tag - 8, r.y - 11, tag, 20}, interface_panel, ui_palette::gold);
                font.text("Suggested", r.x + r.width - tag - 1, r.y - 8, 12, ui_palette::gold);
            }
            eyebrow(font, TextFormat("%zu", i + 1), r.x + r.width - 22, r.y + 14, violet);
            font.text(button.title, r.x + 74, r.y + 13, 19);
            font.text(button.effect.data(), r.x + 74, r.y + 40, 16, green);
            DrawLineEx({r.x + 15, r.y + 72}, {r.x + r.width - 15, r.y + 72}, 1, Fade(muted, .25F));
            font.text(text.helps, r.x + 15, r.y + 82, 15, muted);
        } else {
            const float size = primary ? 19.0F : 16.0F;
            font.text(button.title, r.x + (r.width - font.width(button.title, size)) / 2,
                      r.y + (r.height - size) * .48F - 1, size, primary ? interface_ink : interface_text);
        }
    }
}

void draw_front_page(const UiFont& font, Menu menu, float time, const char* audio_status, Rectangle bounds) {
    DrawRectangleGradientEx(bounds, Color{9, 28, 38, 255}, interface_ink, interface_ink, Color{9, 28, 38, 255});
    for (unsigned i = 0; i < 105; ++i) {
        const unsigned hash = (i + 5) * 2654435761u;
        const float x = bounds.x + (hash >> 7) % static_cast<unsigned>(bounds.width);
        const float y = bounds.y + (hash >> 17) % static_cast<unsigned>(bounds.height);
        DrawCircleSector({x + 3 * std::sin(time * .32F + i), y}, i % 7 == 0 ? 1.25F : .6F,
                         0, 360, 6, Fade(zone_colors[i % 3], i % 7 == 0 ? .24F : .12F));
    }
    switch (menu) {
    case Menu::title: draw_title(font, time, audio_status); break;
    case Menu::guide: draw_guide(font, time); break;
    case Menu::credits: draw_credits(font); break;
    case Menu::atlas: draw_atlas(font, time); break;
    default: break;
    }
}

void draw_evolution(const UiFont& font, const Simulation& run) {
    draw_panel({71, 51, 818, 507});
    eyebrow(font, "SCHOOL EVOLUTION", 96, 68, green);
    font.text(TextFormat("Level %u", run.level()), 93, 87, 57);
    font.text("Your whole school grew.", 96, 147, 18, muted);

    const auto list = [&](const char* label, Color color, float y, unsigned limit, auto matches) {
        draw_panel({96, y, 768, 65}, ui_palette::inset);
        font.text(label, 111, y + 21, 16, color);
        unsigned icon = 0;
        for (unsigned i = 1; i < static_cast<unsigned>(Species::count) && icon < limit; ++i) {
            const auto species = static_cast<Species>(i);
            if (!matches(species)) continue;
            const float x = 308 + 79 * icon++;
            DrawCircleV({x, y + 24}, 20, Fade(color, .085F));
            specimen(species, x + 3, y + 24, 11, 0, color);
            const auto name = species_parameters(species).name;
            font.text(name, x - font.width(name, 10) / 2, y + 46, 10, muted);
        }
        if (icon == 0) font.text("None", 290, y + 22, 16, muted);
    };
    list("Now you can eat:", green, 184, 7, [&](Species species) { return run.newly_edible(species); });
    const auto current = static_cast<unsigned>(zone_at(run.world().depth_at(run.school_center())));
    list("Still dangerous:", ui_palette::ember, 261, 4, [&](Species species) {
        const auto habitat = static_cast<unsigned>(species_parameters(species).habitat);
        return habitat >= current && habitat <= current + 1 && run.relation_to(species) == FoodRelation::danger;
    });
    eyebrow(font, "CHOOSE A TRAIT", 96, 366, violet);
    font.text("Click or press 1 / 2 / 3", 702, 363, 14, muted);
}

}  // namespace abyss
