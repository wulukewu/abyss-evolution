/**
 * @file renderer.hpp
 * @brief Per-frame presentation state, canvas letterboxing layout and the double-buffered frame renderer.
 */

#pragma once

#include "hit_feel.hpp"
#include "hit_particles.hpp"
#include "abyss/simulation.hpp"
#include "ui.hpp"
#include "feedback.hpp"
#include "postfx.hpp"
#include "guide.hpp"
#include "pause_menu.hpp"
#include "settings.hpp"

#include <raylib.h>

namespace abyss {

/**
 * @brief Everything the play loop decides each frame, handed to FrameRenderer::draw().
 *
 * Plain aggregate: menu status, debug overlays, timing readouts, feedback cue
 * span, camera-independent effect levels and impact-capture bookkeeping. The
 * audio_status string is borrowed (not owned) from the audio layer.
 */
struct ViewState {
    Menu menu = Menu::playing;             ///< Current screen deciding which scene composition runs.
    bool hitboxes = false;                 ///< Debug flag drawing collision geometry outlines.
    bool developer_info = false;           ///< Debug flag drawing FPS/tick diagnostics.
    bool demo = false;                     ///< Whether the run is a labelled demo scene with demo-only shortcuts.
    bool demo_help = false;                ///< Demo only: F1 list of every backdoor key is open.
    unsigned demo_speed = 1;               ///< Demo only: simulation steps per real-time step (F10: 1, 2 or 4).
    bool demo_hud = true;                  ///< Demo only: DEMO bar and developer panel on screen (F3 hides both).
    std::optional<AgentId> leviathan;      ///< Id of the Leviathan when present, used for boss cues and music.
    int fps = 0;                           ///< Last measured frames per second when enabled.
    std::optional<double> last_tick_ms;    ///< Duration of the most recent simulation step in ms (dev view only).
    double mean_tick_ms = 0;               ///< Rolling mean simulation step time in ms for the backend overlay.
    std::uint64_t timed_ticks = 0;         ///< Number of steps included in mean_tick_ms.
    Vector2 mouse{};                       ///< Cursor position in canvas coordinates for hover logic.
    std::span<const Feedback> feedback;    ///< Combat cues recorded by the feedback journal this frame.
    float time = 0;                        ///< Wall-clock seconds since launch driving ambient animation.
    LevelBanner banner;                    ///< Level-up announcement and growth pulse; never pauses the run.
    float shake = 0;                       ///< Screen-shake amplitude decaying over frames ([0, ~1]).
    float punch = 0;                       ///< Short camera punch scalar from HitFeel (render-only offset/zoom).
    std::span<const AgentFlash> flashes;   ///< Bodies drawn white-hot this frame (HitFeel), strength 0..1.
    std::span<const AgentFlash> wounds;    ///< Fish the school bit recently, given a health bar (HitFeel), fade 0..1.
    float loss_flash = 0;                  ///< Red flash strength shown after a school member dies.
    float stamina_fill = 1;                ///< Displayed stamina fraction, eased upward for refill.
    bool hold_picture = false;             ///< Whether to replay the frozen impact frame instead of redrawing.
    bool capture_impact = false;           ///< Whether this frame must be captured into the offscreen texture.
    GuideHint hint{};                      ///< Onboarding panel to show this frame (alpha zero hides it).
    Settings settings;                     ///< User preferences: brightness and screen shake are applied while drawing.
    PauseState pause;                      ///< Pause-menu page, focus and drag state.
    bool fullscreen = false;               ///< Window is in borderless fullscreen (shown on the Settings page).
    const char* audio_status = "";         ///< Borrowed status label rendered on menus ("On"/"Muted"/...).
};

/**
 * @brief Letterbox geometry mapping one arbitrary window onto the fixed design canvas.
 */
struct FrameLayout {
    int width;              ///< Physical framebuffer width in pixels.
    int height;             ///< Physical framebuffer height in pixels.
    Vector2 size;           ///< Virtual viewport actually covered (>= canvas on excess area), in canvas units.
    Vector2 menu_origin;    ///< Canvas origin offset centring the 960x600 UI within `size`.

    /**
     * @brief Convert client-area pointer coords into virtual-viewport coordinates.
     * @param window_point Pointer position reported by raylib in client units.
     * @param window_size  Client-area extent used as the scaling denominator.
     * @return Position scaled into the virtual viewport described by size.
     */
    [[nodiscard]] Vector2 mouse_position(Vector2 window_point, Vector2 window_size) const;
    /**
     * @brief Where the 960x600 menu canvas is drawn for one screen.
     *
     * Equals menu_origin, except that during play it is the window origin (the pause button is part of
     * the anchored HUD), and the content-sized cards (pause, victory, Game Over) are centred in the
     * height left over by the margins and, in demo mode, the shortcut bar.
     *
     * @param menu Screen being shown.
     * @param demo Whether the demo shortcut bar is on screen.
     * @param run  Run shown on a card, which sets the card's height.
     * @return Canvas origin in virtual-viewport coordinates; use it for drawing and for the pointer.
     */
    [[nodiscard]] Vector2 menu_origin_for(Menu menu, bool demo, const Simulation& run) const;
    /**
     * @brief Adapt the follow-camera so extra visible ocean stays bounded.
     *
     * Recentres the zoom/offset for aspect ratios other than 8:5 while capping
     * widening so fish remain distinct at extreme shapes.
     *
     * @param camera Camera tracking the school with default canvas framing.
     * @return Copy adjusted for the current virtual viewport.
     */
    [[nodiscard]] Camera2D world_camera(Camera2D camera) const;
};

/**
 * @brief Build the letterbox layout from raw framebuffer dimensions.
 * @param width  Render buffer width in pixels (clamped to >= 1 internally).
 * @param height Render buffer height in pixels.
 * @return Layout whose scale fits the whole canvas within the given space.
 */
[[nodiscard]] FrameLayout frame_layout(int width, int height);

/**
 * @brief Draws one complete frame, optionally freezing an impact screenshot for one extra display cycle.
 *
 * Keeps a persistent render texture sized to the current framebuffer; kills or
 * losses can hold the captured picture across consecutive draws exactly at one
 * texel per pixel before normal rendering resumes.
 */
class FrameRenderer {
public:
    /** @brief Default construction defers any GPU allocation until first use. */
    FrameRenderer() = default;
    /** @brief Releases the retained impact texture if one was ever created. */
    ~FrameRenderer();
    /** @brief Copying is disabled: the class owns an unshareable raylib texture. */
    FrameRenderer(const FrameRenderer&) = delete;
    /** @brief Copy assignment is disabled alongside copy construction. */
    FrameRenderer& operator=(const FrameRenderer&) = delete;
    /**
     * @brief Compose and present the whole game frame for one display cycle.
     * @param font       Shared font atlases.
     * @param simulation Run being visualized (read-only snapshot semantics).
     * @param camera     Follow camera already smoothed toward the school.
     * @param state      Presentation flags/effect levels gathered this frame.
     * @param frame      Letterbox math matching the active framebuffer.
     */
    void draw(const UiFont& font, const Simulation& simulation, Camera2D camera,
              const ViewState& state, const FrameLayout& frame);

private:
    HitParticles hits_;          ///< Presentation-only hit bursts detected by diffing agents between frames.
    PostFx postfx_;              ///< Color/light layers, bloom and depth grading for the world view.
    RenderTexture2D impact_{};   ///< Offscreen texture holding the frozen impact frame.
    bool impact_valid_ = false;  ///< Whether impact_ currently holds reusable content.
};

}  // namespace abyss
