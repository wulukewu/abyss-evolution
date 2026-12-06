/**
 * @file settings.cpp
 * @brief Settings file parsing, serialisation and per-user location.
 */

#include "settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>

namespace abyss {
namespace {

float clean(float value, float low, float high, float fallback) noexcept {
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
    return text;
}

bool read_float(std::string_view text, float& out) {
    const std::string copy(text);
    char* end = nullptr;
    const double value = std::strtod(copy.c_str(), &end);
    if (copy.empty() || end != copy.c_str() + copy.size() || !std::isfinite(value)) return false;
    out = static_cast<float>(value);
    return true;
}

bool read_bool(std::string_view text, bool& out) {
    if (text == "true" || text == "1" || text == "on" || text == "yes") { out = true; return true; }
    if (text == "false" || text == "0" || text == "off" || text == "no") { out = false; return true; }
    return false;
}

}  // namespace

Settings clamped(Settings s) noexcept {
    const Settings defaults;
    s.master = clean(s.master, 0, 1, defaults.master);
    s.music = clean(s.music, 0, 1, defaults.music);
    s.sfx = clean(s.sfx, 0, 1, defaults.sfx);
    s.brightness = clean(s.brightness, Settings::min_brightness, Settings::max_brightness, defaults.brightness);
    return s;
}

Settings parse_settings(std::string_view text) {
    Settings result;
    while (!text.empty()) {
        const auto newline = text.find('\n');
        auto line = trim(text.substr(0, newline));
        text = newline == std::string_view::npos ? std::string_view{} : text.substr(newline + 1);
        const auto equals = line.find('=');
        if (line.empty() || line.front() == '#' || line.front() == ';' || equals == std::string_view::npos) continue;
        const auto key = trim(line.substr(0, equals));
        const auto value = trim(line.substr(equals + 1));
        float number = 0;
        bool flag = false;
        if (key == "master_volume") { if (read_float(value, number)) result.master = number; }
        else if (key == "music_volume") { if (read_float(value, number)) result.music = number; }
        else if (key == "sfx_volume") { if (read_float(value, number)) result.sfx = number; }
        else if (key == "brightness") { if (read_float(value, number)) result.brightness = number; }
        else if (key == "muted") { if (read_bool(value, flag)) result.muted = flag; }
        else if (key == "screen_shake") { if (read_bool(value, flag)) result.screen_shake = flag; }
        else if (key == "hints") { if (read_bool(value, flag)) result.hints = flag; }
        else if (key == "fullscreen") { if (read_bool(value, flag)) result.fullscreen = flag; }
    }
    return clamped(result);
}

std::string serialize_settings(const Settings& settings) {
    const auto s = clamped(settings);
    char buffer[512];
    std::snprintf(buffer, sizeof buffer,
                  "# Abyss: Evolution settings. Edited by the pause menu; safe to delete.\n"
                  "master_volume=%.2f\nmusic_volume=%.2f\nsfx_volume=%.2f\nmuted=%s\n"
                  "brightness=%.2f\nscreen_shake=%s\nhints=%s\nfullscreen=%s\n",
                  s.master, s.music, s.sfx, s.muted ? "true" : "false", s.brightness,
                  s.screen_shake ? "true" : "false", s.hints ? "true" : "false", s.fullscreen ? "true" : "false");
    return buffer;
}

std::filesystem::path settings_path() {
    const auto env = [](const char* name) -> std::filesystem::path {
        const char* value = std::getenv(name);
        return value && *value ? std::filesystem::path(value) : std::filesystem::path();
    };
#if defined(_WIN32)
    const auto base = env("APPDATA");
    if (base.empty()) return {};
    return base / "AbyssEvolution" / "settings.ini";
#elif defined(__APPLE__)
    const auto home = env("HOME");
    if (home.empty()) return {};
    return home / "Library" / "Application Support" / "AbyssEvolution" / "settings.ini";
#else
    auto base = env("XDG_CONFIG_HOME");
    if (base.empty()) {
        const auto home = env("HOME");
        if (home.empty()) return {};
        base = home / ".config";
    }
    return base / "abyss-evolution" / "settings.ini";
#endif
}

Settings load_settings(const std::filesystem::path& path) {
    try {
        if (path.empty()) return {};
        std::ifstream file(path);
        if (!file) return {};
        std::ostringstream text;
        text << file.rdbuf();
        return parse_settings(text.str());
    } catch (...) {
        return {};
    }
}

bool save_settings(const std::filesystem::path& path, const Settings& settings) {
    try {
        if (path.empty()) return false;
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        std::ofstream file(path, std::ios::trunc);
        if (!file) return false;
        file << serialize_settings(settings);
        return static_cast<bool>(file);
    } catch (...) {
        return false;
    }
}

}  // namespace abyss
