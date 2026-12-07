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
constexpr Rectangle back_button{760, 32, 144, ui_metrics::secondary_height};
constexpr Rectangle pause_button{ui_metrics::margin, ui_metrics::top_row_y, 36, ui_metrics::top_row_height};
constexpr std::array zone_colors{Color{112, 200, 196, 255}, Color{128, 164, 214, 255}, violet};

}  // namespace

void specimen(Species species, float x, float y, float size, float time, Color tint, FoodRelation relation,
              float opacity) {
    const Agent sample{static_cast<AgentId>(species) + 17, species, {x, y}, {72, 0}, size};
    draw_relation(sample, relation, time, opacity);
    draw_creature(sample, time, tint, opacity);
}

namespace {

void eyebrow(const UiFont& font, const char* value, float x, float y, Color tint = muted) {
    font.text(value, x, y, ui_type::caption, tint, 1.55F);
}

void field_header(const UiFont& font, const char* section, const char* title) {
    eyebrow(font, section, 56, 34, green);
    font.text(title, 53, 51, ui_type::title);
    DrawLineEx({56, 105}, {904, 105}, 1, Fade(muted, .30F));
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
    font.text("Midnight Zone", 633, 493, ui_type::small, muted);

    eyebrow(font, "ABYSS: EVOLUTION", 55, 44, green);
    font.text("ABYSS", 46, 96, ui_type::display, interface_text, -1.7F);
    font.text("E V O L U T I O N", 56, 204, ui_type::heading, violet);
    font.text("Lead a school into the deep.", 57, 257, ui_type::large);
    font.text("Feed, evolve and take on the Leviathan.", 57, 288, ui_type::body, muted);
    DrawLineEx({56, 537}, {904, 537}, 1, Fade(muted, .28F));
    eyebrow(font, "M  /  AUDIO", 56, 552);
    font.text(audio_status, 180, 550, ui_type::small, violet);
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
        draw_panel(card, interface_panel, ui_palette::edge, ui_metrics::radius_card);
        eyebrow(font, TextFormat("0%zu", i + 1), card.x + 18, card.y + 15, violet);
        font.text(titles[i], card.x + 18, card.y + 92, ui_type::heading);
        font.text(notes[i], card.x + 18, card.y + 128, ui_type::body, muted);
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
        draw_panel({x, 124, 414, music ? 182.0F : 312.0F}, interface_panel, ui_palette::edge,
                   ui_metrics::radius_card);
        eyebrow(font, name, x + 17, 137, violet);
        for (std::size_t i = 0; i < items.size(); ++i) {
            const float y = 164 + 32 * i;
            const char* license = music && i == 1 ? "CC BY 4.0" : "CC0";
            font.text(items[i].title, x + 17, y - 4, ui_type::body);
            font.text(items[i].source, x + 17, y + 12, ui_type::caption, muted);
            font.text(items[i].author, x + 235, y + 1, ui_type::small, muted);
            font.text(license, x + 398 - font.width(license, ui_type::caption), y + 2, ui_type::caption, muted);
            DrawLineEx({x + 17, y + 26}, {x + 397, y + 26}, 1, Fade(muted, .16F));
        }
    };
    column(music_credits, "MUSIC", 56, true);
    column(effect_credits, "SOUND EFFECTS", 490, false);
    draw_panel({56, 320, 414, 116}, interface_panel, ui_palette::edge, ui_metrics::radius_card);
    eyebrow(font, "TYPEFACE", 73, 336, violet);
    font.text("Inter", 73, 361, ui_type::heading);
    font.text("The Inter Project Authors  /  SIL OFL 1.1", 73, 391, ui_type::small, muted);
    font.text("Google Fonts", 73, 411, ui_type::caption, muted);
    draw_panel({56, 450, 848, 79}, interface_panel, ui_palette::edge, ui_metrics::radius_card);
    font.text("\"Dark Fog\" Kevin MacLeod (incompetech.com) Licensed under Creative Commons:", 73, 464, ui_type::body);
    font.text("By Attribution 4.0 License http://creativecommons.org/licenses/by/4.0/", 73, 489, ui_type::body, muted);
    font.text("Source links and full asset references: docs/REFERENCES.md", 56, 549, ui_type::small, muted);
}

/// How far each atlas portrait reaches above and below its centre, in units of the draw size
/// (measured on screen; species order from shoal to leviathan).
struct Extent { float top, bottom; };
constexpr std::array atlas_extents{
    Extent{.45F, .36F}, Extent{.68F, .51F}, Extent{.98F, .94F}, Extent{.96F, .92F},
    Extent{.41F, .41F}, Extent{.84F, 1.98F}, Extent{.59F, .55F}, Extent{.48F, .48F},
    Extent{.91F, .36F}, Extent{.51F, .46F}, Extent{.83F, 1.69F}, Extent{1.07F, .85F},
};
static_assert(atlas_extents.size() == static_cast<std::size_t>(Species::count) - 1, "One extent per wild species");

void draw_atlas(const UiFont& font, float time) {
    field_header(font, "FIELD GUIDE", "Species atlas");
    for (int row = 0; row < 3; ++row) {
        const float y = 128 + row * 137;
        const auto tint = zone_colors[row];
        eyebrow(font, zone_parameters(static_cast<Zone>(row)).name, 56, y, tint);
        for (int col = 0; col < 4; ++col) {
            const float x = 56 + col * 214;
            const auto kind = static_cast<Species>(1 + col + row * 4);
            draw_panel({x, y + 20, 205, 103}, interface_panel, ui_palette::edge, ui_metrics::radius_card);
            // Every tile keeps the same picture box above the name; only a taller portrait is shrunk.
            constexpr float box_top = 24, box_height = 65;
            const auto extent = atlas_extents[static_cast<std::size_t>(col + row * 4)];
            const float size = std::min(22 + col * 1.7F, box_height / (extent.top + extent.bottom));
            const float centre = y + box_top + box_height * .5F + (extent.top - extent.bottom) * .5F * size;
            specimen(kind, x + 105, centre, size, time, tint);
            font.text(species_parameters(kind).name, x + 12, y + 95, ui_type::body);
        }
    }
    font.text("Silhouettes shown at similar scale for comparison.", 56, 550, ui_type::small, muted);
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

/// Plain-language text per trait: a name that says what changes and a line that says when it helps.
/// The effects mirror Simulation::update_evolution (src/evolution.cpp).
struct TraitText { const char* name; const char* helps; };
constexpr std::array trait_text{
    TraitText{"Faster Swimming", "Escape lunges and chase down prey"},
    TraitText{"More Fish", "New fish are born sooner"},
    TraitText{"Wider View", "See farther; more light in the deep"},
    TraitText{"Sharper Teeth", "Gang up on big fish and the Leviathan"},
    TraitText{"Longer Frenzy", "More Frenzy time, more stamina"},
};

/// Colour of a food relation, matching the rings and rims in the world.
Color relation_color(FoodRelation relation) {
    return relation == FoodRelation::swallow ? ui_palette::mint
        : relation == FoodRelation::swarm ? ui_palette::gold : ui_palette::ember;
}

}  // namespace

const char* trait_name(Upgrade trait) noexcept { return trait_text[static_cast<std::size_t>(trait)].name; }
Icon trait_pictogram(Upgrade trait) noexcept { return trait_icon(trait); }
const char* trait_summary(Upgrade trait) noexcept { return trait_text[static_cast<std::size_t>(trait)].helps; }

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

Rectangle UiZones::clear(Rectangle item, float screen_height) const noexcept {
    constexpr float gap = ui_metrics::stack_gap;
    // Each pass can only push further in a zone's own direction, so this settles within count_ passes.
    for (std::size_t pass = 0; pass <= count_; ++pass) {
        bool moved = false;
        for (std::size_t i = 0; i < count_; ++i) {
            const auto& zone = zones_[i];
            const bool overlap = item.x < zone.x + zone.width + gap && item.x + item.width > zone.x - gap &&
                                 item.y < zone.y + zone.height + gap && item.y + item.height > zone.y - gap;
            if (!overlap) continue;
            const bool upper = zone.y + zone.height * .5F < screen_height * .5F;
            item.y = upper ? zone.y + zone.height + gap : zone.y - gap - item.height;
            moved = true;
        }
        if (!moved) break;
    }
    return item;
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

bool run_in_progress(Menu menu) noexcept {
    return menu == Menu::playing || menu == Menu::paused || menu == Menu::victory || menu == Menu::restart;
}

UiLayout layout(Menu menu, const Simulation&) {
    UiLayout result;
    const auto add = [&](Rectangle rect, UiAction action, const char* label) {
        result.buttons[result.count++] = {rect, action, label};
    };
    using namespace ui_metrics;
    // Buttons stacked in one column share a width and are separated by button_gap.
    float top = 0, left = 0, width = 0;
    const auto column = [&](float x, float y, float w) { left = x, top = y, width = w; };
    const auto stack = [&](UiAction action, const char* label, bool primary = false) {
        const float height = primary ? primary_height : secondary_height;
        add({left, top, width, height}, action, label);
        top += height + button_gap;
    };
    switch (menu) {
    case Menu::title: {
        column(56, 350, 344);
        stack(UiAction::start, "Start game", true);
        const float half = (width - button_gap) * .5F;
        const float second = left + half + button_gap, row = top + secondary_height + button_gap;
        add({left, top, half, secondary_height}, UiAction::guide, "How to play");
        add({second, top, half, secondary_height}, UiAction::credits, "Credits");
        add({left, row, half, secondary_height}, UiAction::fullscreen,
            IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Windowed" : "Fullscreen");
        add({second, row, half, secondary_height}, UiAction::quit, "Quit");
        break;
    }
    case Menu::guide:
        add({56, 534, 169, secondary_height}, UiAction::atlas, "Species atlas");
        [[fallthrough]];
    case Menu::credits:
    case Menu::atlas:
        add(back_button, UiAction::back, menu == Menu::atlas ? "How to play" : "Main menu");
        break;
    case Menu::playing:
        add(pause_button, UiAction::pause, "Pause");
        break;
    case Menu::paused:
        column(side_x, 128, side_width);
        stack(UiAction::resume, "Resume", true);
        stack(UiAction::restart, "Restart");
        stack(UiAction::quit, "Quit");
        add({content_x, 56, 118, 34}, UiAction::tab_overview, "Overview");
        add({content_x + 126, 56, 118, 34}, UiAction::tab_settings, "Settings");
        break;
    case Menu::victory:
        column(side_x, 240, side_width);
        stack(UiAction::resume, "Continue", true);
        stack(UiAction::restart, "Restart");
        stack(UiAction::quit, "Quit");
        break;
    case Menu::restart:
        column(324, 304, 312);
        stack(UiAction::confirm, "Restart run", true);
        stack(UiAction::cancel, "Cancel");
        break;
    case Menu::quit:
        column(324, 304, 312);
        stack(UiAction::exit, "Quit game", true);
        stack(UiAction::cancel, "Cancel");
        break;
    case Menu::extinct:
        column(side_x, 240, side_width);
        stack(UiAction::confirm, "Restart", true);
        stack(UiAction::quit, "Quit");
        break;
    case Menu::demo:
        column(277, 208, 406);
        for (std::size_t i = 0; i < demo_scene_names.size(); ++i) {
            stack(static_cast<UiAction>(static_cast<unsigned>(UiAction::demo_opening) + i), demo_scene_names[i]);
        }
        break;
    }
    return result;
}

void draw_panel(Rectangle bounds, Color fill, Color rim, float radius) {
    const float round = ui_metrics::roundness(bounds, radius);
    DrawRectangleRounded(bounds, round, 8, fill);
    DrawRectangleRoundedLinesEx(bounds, round, 8, 1, rim);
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
        // The one action a screen is about: start, resume/continue, (confirm) restart or leave.
        const bool primary = button.action == UiAction::start || button.action == UiAction::resume ||
                             button.action == UiAction::confirm || button.action == UiAction::exit;
        const auto r = button.bounds;
        if (button.action == UiAction::pause) {
            // In-game corner button: same effect as Esc, with an "Esc" hint on hover.
            draw_panel(r, highlight ? ui_palette::hover : interface_panel, highlight ? green : ui_palette::edge,
                       ui_metrics::radius_control);
            draw_icon(Icon::pause, {r.x + r.width * .5F, r.y + r.height * .5F}, 9,
                      highlight ? interface_text : muted);
            if (highlight) {
                const float tip = font.width("Esc", ui_type::small) + 14;
                draw_panel({r.x + r.width + 6, r.y + 5, tip, 22}, interface_panel, ui_palette::edge,
                           ui_metrics::radius_control);
                font.text("Esc", r.x + r.width + 13, r.y + 8, ui_type::small, muted);
            }
            continue;
        }
        const Color fill = primary ? ColorLerp(green, ui_palette::text, highlight ? .25F : 0.0F)
            : highlight ? ui_palette::hover : interface_panel;
        draw_panel(r, fill, highlight || primary ? green : ui_palette::edge, ui_metrics::radius_control);
        const float size = primary ? ui_type::large : ui_type::body;
        font.text(button.title, r.x + (r.width - font.width(button.title, size)) / 2,
                  r.y + (r.height - size) * .48F - 1, size, primary ? interface_ink : interface_text);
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

float LevelBanner::alpha() const noexcept {
    if (!active()) return 0;
    return std::clamp(std::min(age / .25F, (duration - age) / .6F), 0.0F, 1.0F);
}

float LevelBanner::pulse() const noexcept {
    return age < pulse_time ? std::sin(PI * age / pulse_time) : 0.0F;
}

Rectangle draw_level_banner(const UiFont& font, const LevelBanner& banner, float width, float bottom, float time) {
    const float alpha = banner.alpha();
    if (alpha <= .01F) return {};
    struct Change { Species species; FoodRelation before, after; };
    std::array<Change, static_cast<std::size_t>(Species::count)> changes{};
    std::size_t count = 0;
    for (unsigned i = 1; i < static_cast<unsigned>(Species::count); ++i) {
        const auto species = static_cast<Species>(i);
        const float size = species_parameters(species).size;
        const auto before = food_relation(school_body_size(banner.from), size);
        const auto after = food_relation(school_body_size(banner.to), size);
        if (before != after) changes[count++] = {species, before, after};
    }

    constexpr float cell_height = 40, cell_gap = 18, text_left = 44, chip = 37;
    constexpr float name_size = ui_type::caption, level_size = ui_type::large;
    constexpr float pad = ui_metrics::panel_padding, header = 46;
    const auto word = [](FoodRelation relation) {
        return relation == FoodRelation::swallow ? "now edible" : relation == FoodRelation::swarm ? "gang up" : "danger";
    };
    // One cell width for every changed species, so rows of cells can be centred like the header.
    float cell_width = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const float text = std::max(font.width(species_parameters(changes[i].species).name, name_size),
                                    chip + font.width(word(changes[i].after), name_size));
        cell_width = std::max(cell_width, text_left + text);
    }
    const std::size_t columns = std::clamp<std::size_t>(count, 1, 4);
    const std::size_t rows = (count + columns - 1) / columns;
    const auto row_width = [&](std::size_t cells) {
        return cells ? cell_width * static_cast<float>(cells) + cell_gap * static_cast<float>(cells - 1) : 0.0F;
    };
    const char* level = TextFormat("LEVEL %u", banner.to);
    const float level_width = font.width(level, level_size);
    const auto trait = trait_for_level(banner.to);
    const float trait_width = trait
        ? 32 + std::max(font.width(trait_name(*trait), ui_type::body),
                        font.width(trait_summary(*trait), ui_type::caption)) : 0.0F;
    const float head_width = level_width + 22 + trait_width;
    const float panel_width = 2 * pad + std::max(head_width, row_width(std::min(count, columns)));
    const float height = header + cell_height * static_cast<float>(rows) + 8;
    const float x = (width - panel_width) * .5F;
    const float y = bottom - height + (1 - alpha) * 8;
    draw_panel({x, y, panel_width, height}, Fade(interface_panel, alpha), Fade(violet, .55F * alpha));

    const float head_x = x + (panel_width - head_width) * .5F;
    font.text(TextFormat("LEVEL %u", banner.to), head_x, y + 13, level_size, Fade(violet, alpha));
    if (trait) {
        const float icon_x = head_x + level_width + 22;
        DrawCircleV({icon_x + 11, y + 23}, 13, Fade(violet, .15F * alpha));
        draw_icon(trait_icon(*trait), {icon_x + 11, y + 23}, 8, Fade(violet, alpha));
        font.text(trait_name(*trait), icon_x + 32, y + 7, ui_type::body, Fade(interface_text, alpha));
        font.text(trait_summary(*trait), icon_x + 32, y + 26, ui_type::caption, Fade(muted, alpha));
    }
    DrawLineEx({x + pad, y + header - 2}, {x + panel_width - pad, y + header - 2}, 1, Fade(muted, .25F * alpha));

    for (std::size_t i = 0; i < count; ++i) {
        const auto& change = changes[i];
        const std::size_t row = i / columns;
        const float left = x + (panel_width - row_width(std::min(columns, count - row * columns))) * .5F;
        const float cx = left + (cell_width + cell_gap) * static_cast<float>(i % columns);
        const float cy = y + header + cell_height * static_cast<float>(row);
        const Color now = relation_color(change.after);
        DrawCircleV({cx + 18, cy + 20}, 18, Fade(now, .13F * alpha));
        specimen(change.species, cx + 18, cy + 20, 10, time, now, FoodRelation::swallow, alpha);
        font.text(species_parameters(change.species).name, cx + text_left, cy + 5, name_size, Fade(interface_text, alpha));
        // Chip: old colour -> new colour, then the new rule in words.
        DrawCircleV({cx + 48, cy + 28}, 4, Fade(relation_color(change.before), alpha));
        DrawLineEx({cx + 55, cy + 28}, {cx + 64, cy + 28}, 1.4F, Fade(muted, alpha));
        DrawLineEx({cx + 61, cy + 25}, {cx + 64, cy + 28}, 1.4F, Fade(muted, alpha));
        DrawLineEx({cx + 61, cy + 31}, {cx + 64, cy + 28}, 1.4F, Fade(muted, alpha));
        DrawCircleV({cx + 72, cy + 28}, 5, Fade(now, alpha));
        font.text(word(change.after), cx + text_left + chip, cy + 22, name_size, Fade(now, alpha));
    }
    return {x, y, panel_width, height};
}

}  // namespace abyss
