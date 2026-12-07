#include "postfx.hpp"

#include "ui.hpp"

#include <rlgl.h>

#include <algorithm>
#include <array>

namespace abyss {
namespace {

// Separable 9-tap Gaussian using linear sampling (5 fetches per axis).
constexpr const char* blur_source = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 direction;
out vec4 finalColor;
void main() {
    vec2 a = direction * 1.3846153846;
    vec2 b = direction * 3.2307692308;
    vec3 sum = texture(texture0, fragTexCoord).rgb * 0.2270270270;
    sum += (texture(texture0, fragTexCoord + a).rgb + texture(texture0, fragTexCoord - a).rgb) * 0.3162162162;
    sum += (texture(texture0, fragTexCoord + b).rgb + texture(texture0, fragTexCoord - b).rgb) * 0.0702702703;
    finalColor = vec4(sum, 1.0);
}
)";

// Grade the color layer toward the depth palette, then add light on top.
constexpr const char* composite_source = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform sampler2D glowTex;
uniform sampler2D bloomTex;
uniform sampler2D wideTex;
uniform vec2 resolution;
uniform vec4 view;
uniform float time;
uniform vec3 shadowColor;
uniform vec3 highlightColor;
uniform vec4 grade;      // x: palette pull, y: desaturation, z: surface light, w: vignette
uniform vec3 lightGain;  // x: sharp glow, y: tight bloom, z: wide bloom
uniform float brightness; // user exposure factor, 1 = the shipped look
out vec4 finalColor;

float caustic(vec2 p) {
    vec2 q = p * 0.034;
    float t = time * 0.42;
    vec2 w = q + 0.85 * vec2(sin(q.y * 1.37 + t), cos(q.x * 1.11 - t * 0.83));
    float a = abs(sin(w.x * 2.03 + t) + sin(w.y * 2.31 - t * 1.13) + sin((w.x + w.y) * 1.41 + t * 0.71));
    return pow(clamp(1.0 - a / 1.45, 0.0, 1.0), 7.0);
}

void main() {
    vec2 screen = vec2(gl_FragCoord.x / resolution.x, 1.0 - gl_FragCoord.y / resolution.y);
    vec3 c = texture(texture0, fragTexCoord).rgb;
    float luma = dot(c, vec3(0.2126, 0.7152, 0.0722));
    // Saturated accents (player, danger, food, UI-like cues) keep their color;
    // muted environment and neutral creatures are pulled into the depth palette.
    float high = max(c.r, max(c.g, c.b));
    float saturation = high > 0.001 ? (high - min(c.r, min(c.g, c.b))) / high : 0.0;
    float keep = smoothstep(0.42, 0.80, saturation) * smoothstep(0.25, 0.55, high);
    vec3 mapped = mix(shadowColor, highlightColor, smoothstep(0.0, 0.92, luma));
    c = mix(c, mix(vec3(luma), c, 1.0 - grade.y), 1.0 - keep);
    c = mix(c, mapped, grade.x * (1.0 - keep));

    // Light falls from the surface: brighter top, deeper bottom, moving caustics.
    // Both are underwater effects; the sky above the waterline (world y < 0) keeps its own gradient.
    vec2 world = view.xy + screen * view.zw;
    float wet = smoothstep(-6.0, 30.0, world.y);
    c *= 1.0 + grade.z * (0.08 - 0.26 * screen.y) * wet;
    c += vec3(0.62, 0.96, 0.90) * caustic(world) * grade.z * (0.022 - 0.016 * screen.y) * wet;

    c += texture(glowTex, fragTexCoord).rgb * lightGain.x;
    c += texture(bloomTex, fragTexCoord).rgb * lightGain.y;
    c += texture(wideTex, fragTexCoord).rgb * lightGain.z;

    vec2 edge = (screen - 0.5) * vec2(1.0, 1.22);
    c *= mix(1.0, smoothstep(0.98, 0.22, length(edge)), grade.w);
    c *= brightness;
    // Hue-preserving soft shoulder: stacked light rolls off instead of clipping to white.
    float peak = max(c.r, max(c.g, c.b));
    if (peak > 0.78) {
        float over = peak - 0.78;
        c *= (0.78 + over / (1.0 + over * 4.0)) / peak;
    }
    finalColor = vec4(c, 1.0);
}
)";

enum Location {
    glow_tex, bloom_tex, wide_tex, resolution, view, time, shadow, highlight, grade, gain, brightness, direction, count
};
static_assert(count <= 16);

struct Grade {
    Vector3 shadow, highlight;
    float pull, desaturation, surface, vignette;
    Vector3 gain;
};

// Keyframes per depth band (docs/ART_DIRECTION.md section 3). Toned down after the owner's
// Mac check (2026-12-05): bright areas no longer pulled toward white, about a third less light.
constexpr Grade sunlight{{.028F, .105F, .138F}, {.66F, .84F, .82F}, .26F, .22F, 1.0F, .38F, {.34F, .52F, .34F}};
constexpr Grade twilight{{.016F, .040F, .100F}, {.50F, .64F, .80F}, .32F, .32F, .18F, .44F, {.38F, .58F, .44F}};
constexpr Grade midnight{{.008F, .024F, .036F}, {.42F, .58F, .66F}, .30F, .34F, .0F, .44F, {.34F, .46F, .38F}};

float smooth(float lower, float upper, float value) {
    const auto t = std::clamp((value - lower) / (upper - lower), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

Vector3 mix(Vector3 a, Vector3 b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

Grade mix(const Grade& a, const Grade& b, float t) {
    const auto f = [t](float x, float y) { return x + (y - x) * t; };
    return {mix(a.shadow, b.shadow, t), mix(a.highlight, b.highlight, t), f(a.pull, b.pull),
            f(a.desaturation, b.desaturation), f(a.surface, b.surface), f(a.vignette, b.vignette),
            mix(a.gain, b.gain, t)};
}

Grade grade_at(float depth) {
    // Zone edges are 0.25 and 0.60; blend across each edge instead of snapping.
    const auto upper = mix(sunlight, twilight, smooth(.17F, .33F, depth));
    return mix(upper, midnight, smooth(.53F, .63F, depth));
}

RenderTexture2D target(int width, int height) {
    auto texture = LoadRenderTexture(std::max(1, width), std::max(1, height));
    SetTextureFilter(texture.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(texture.texture, TEXTURE_WRAP_CLAMP);
    return texture;
}

void unload(RenderTexture2D& texture) {
    if (texture.id) UnloadRenderTexture(texture);
    texture = {};
}

/// Copy a whole layer into another target without blending, optionally through a shader.
void copy(const RenderTexture2D& from, RenderTexture2D& to) {
    const auto source = Rectangle{0, 0, static_cast<float>(from.texture.width), -static_cast<float>(from.texture.height)};
    const auto dest = Rectangle{0, 0, static_cast<float>(to.texture.width), static_cast<float>(to.texture.height)};
    DrawTexturePro(from.texture, source, dest, {}, 0, WHITE);
}

}  // namespace

PostFx::~PostFx() { release(); }

void PostFx::release() {
    for (auto* texture : {&color_, &glow_, &bloom_[0], &bloom_[1], &wide_[0], &wide_[1]}) unload(*texture);
    if (composite_.id) UnloadShader(composite_);
    if (blur_.id) UnloadShader(blur_);
    composite_ = {};
    blur_ = {};
    width_ = height_ = 0;
}

bool PostFx::prepare(int width, int height) {
    if (failed_) return false;
    if (!composite_.id) {
        composite_ = LoadShaderFromMemory(nullptr, composite_source);
        blur_ = LoadShaderFromMemory(nullptr, blur_source);
        if (!IsShaderValid(composite_) || !IsShaderValid(blur_) || composite_.id == rlGetShaderIdDefault() ||
            blur_.id == rlGetShaderIdDefault()) {
            TraceLog(LOG_WARNING, "POSTFX: shaders unavailable, drawing the world directly");
            failed_ = true;
            return false;
        }
        constexpr std::array<std::pair<Location, const char*>, count - 1> names{{
            {glow_tex, "glowTex"}, {bloom_tex, "bloomTex"}, {wide_tex, "wideTex"}, {resolution, "resolution"},
            {view, "view"}, {time, "time"}, {shadow, "shadowColor"}, {highlight, "highlightColor"},
            {grade, "grade"}, {gain, "lightGain"}, {brightness, "brightness"},
        }};
        for (const auto& [index, name] : names) locations_[index] = GetShaderLocation(composite_, name);
        locations_[direction] = GetShaderLocation(blur_, "direction");
    }
    if (width != width_ || height != height_) {
        for (auto* texture : {&color_, &glow_, &bloom_[0], &bloom_[1], &wide_[0], &wide_[1]}) unload(*texture);
        width_ = width;
        height_ = height;
        // Supersample the world so traced polygon edges are anti-aliased when scaled down;
        // large (e.g. Retina) framebuffers already have the pixels and stay at 1x.
        const float supersample = width <= 1700 ? 2.0F : width <= 2700 ? 1.5F : 1.0F;
        layer_width_ = static_cast<int>(width * supersample);
        layer_height_ = static_cast<int>(height * supersample);
        color_ = target(layer_width_, layer_height_);
        glow_ = target(layer_width_, layer_height_);
        for (auto& texture : bloom_) texture = target(width / 4, height / 4);
        for (auto& texture : wide_) texture = target(width / 12, height / 12);
        for (auto* texture : {&color_, &glow_, &bloom_[0], &bloom_[1], &wide_[0], &wide_[1]}) {
            if (!IsRenderTextureValid(*texture)) {
                TraceLog(LOG_WARNING, "POSTFX: render targets unavailable, drawing the world directly");
                release();
                failed_ = true;
                return false;
            }
        }
    }
    return true;
}

void PostFx::begin_color() {
    BeginTextureMode(color_);
    ClearBackground(interface_ink);
}

void PostFx::end_color() { EndTextureMode(); }

void PostFx::begin_glow() {
    BeginTextureMode(glow_);
    ClearBackground(BLANK);
    BeginBlendMode(BLEND_ADDITIVE);
}

void PostFx::blur(RenderTexture2D& from, RenderTexture2D& to, float dx, float dy) {
    BeginTextureMode(to);
    BeginShaderMode(blur_);
    const float step[2]{dx / static_cast<float>(from.texture.width), dy / static_cast<float>(from.texture.height)};
    SetShaderValue(blur_, locations_[direction], step, SHADER_UNIFORM_VEC2);
    copy(from, to);
    EndShaderMode();
    EndTextureMode();
}

void PostFx::end_glow() {
    EndBlendMode();
    EndTextureMode();
    // Downsample without blending so faint additive light is not weighted by alpha.
    rlDisableColorBlend();
    BeginTextureMode(bloom_[0]);
    copy(glow_, bloom_[0]);
    EndTextureMode();
    blur(bloom_[0], bloom_[1], 1, 0);
    blur(bloom_[1], bloom_[0], 0, 1);
    blur(bloom_[0], bloom_[1], 2.2F, 0);
    blur(bloom_[1], bloom_[0], 0, 2.2F);
    BeginTextureMode(wide_[0]);
    copy(bloom_[0], wide_[0]);
    EndTextureMode();
    blur(wide_[0], wide_[1], 1.6F, 0);
    blur(wide_[1], wide_[0], 0, 1.6F);
    rlDrawRenderBatchActive();
    rlEnableColorBlend();
}

void PostFx::composite(const GradeParams& params) {
    const auto g = grade_at(params.depth);
    const float size[2]{static_cast<float>(width_), static_cast<float>(height_)};
    const float view_rect[4]{params.view.x, params.view.y, params.view.width, params.view.height};
    const float grade_values[4]{g.pull, g.desaturation, g.surface, g.vignette};
    rlDisableColorBlend();
    BeginShaderMode(composite_);
    SetShaderValueTexture(composite_, locations_[glow_tex], glow_.texture);
    SetShaderValueTexture(composite_, locations_[bloom_tex], bloom_[0].texture);
    SetShaderValueTexture(composite_, locations_[wide_tex], wide_[0].texture);
    SetShaderValue(composite_, locations_[resolution], size, SHADER_UNIFORM_VEC2);
    SetShaderValue(composite_, locations_[view], view_rect, SHADER_UNIFORM_VEC4);
    SetShaderValue(composite_, locations_[time], &params.time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite_, locations_[shadow], &g.shadow, SHADER_UNIFORM_VEC3);
    SetShaderValue(composite_, locations_[highlight], &g.highlight, SHADER_UNIFORM_VEC3);
    SetShaderValue(composite_, locations_[grade], grade_values, SHADER_UNIFORM_VEC4);
    SetShaderValue(composite_, locations_[gain], &g.gain, SHADER_UNIFORM_VEC3);
    SetShaderValue(composite_, locations_[brightness], &params.brightness, SHADER_UNIFORM_FLOAT);
    DrawTexturePro(color_.texture, {0, 0, static_cast<float>(layer_width_), -static_cast<float>(layer_height_)},
                   {0, 0, size[0], size[1]}, {}, 0, WHITE);
    EndShaderMode();
    rlDrawRenderBatchActive();
    rlEnableColorBlend();
}

}  // namespace abyss
