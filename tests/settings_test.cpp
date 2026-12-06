#include "settings.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>

namespace {
bool check(bool condition, const char* what) {
    if (!condition) std::cerr << "FAILED: " << what << "\n";
    return condition;
}
}  // namespace

int main() {
    using namespace abyss;
    bool ok = true;

    const Settings defaults;
    ok &= check(parse_settings("") == defaults, "empty text gives defaults");
    ok &= check(parse_settings("\x01\xff garbage\n===\n=\nmaster_volume\n") == defaults, "garbage gives defaults");

    const auto loud = parse_settings("master_volume=7\nmusic_volume=-3\nsfx_volume=nan\nbrightness=9\n");
    ok &= check(loud.master == 1.0F && loud.music == 0.0F && loud.sfx == defaults.sfx && loud.brightness == 1.3F,
                "values are clamped and non-finite ignored");
    ok &= check(parse_settings("brightness=0.1").brightness == 0.7F, "brightness lower bound");

    Settings custom;
    custom.master = .5F; custom.music = .25F; custom.sfx = .75F; custom.muted = true;
    custom.brightness = 1.2F; custom.screen_shake = false; custom.hints = false; custom.fullscreen = true;
    ok &= check(parse_settings(serialize_settings(custom)) == custom, "serialize round trip");
    ok &= check(parse_settings("# note\n  hints = off \r\nunknown=1\nmuted=maybe\n").hints == false, "tolerant parsing");
    ok &= check(parse_settings("muted=maybe").muted == false, "bad boolean ignored");

    const auto dir = std::filesystem::temp_directory_path() / "abyss_settings_test";
    std::filesystem::remove_all(dir);
    const auto file = dir / "nested" / "settings.ini";
    ok &= check(load_settings(file) == defaults, "missing file gives defaults");
    ok &= check(save_settings(file, custom), "save creates directories");
    ok &= check(load_settings(file) == custom, "file round trip");
    ok &= check(!save_settings({}, custom), "empty path is a no-op");
    std::filesystem::remove_all(dir);

    return ok ? 0 : 1;
}
