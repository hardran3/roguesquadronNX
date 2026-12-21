// Switch definitions for symbols the game-side src/ files expect from the PC frontend (src/main, src/input).
// RT64 draws the game now, so the Factor 5 hooks, counters and present-queue state come from RT64 itself and
// from src/video/rt64_render_context.cpp. Only the PC input/window and RenderDoc stubs stay here.
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <string>

extern "C" {
    volatile uint8_t* volatile g_recomp_rdram_for_wp_raw = nullptr;

    // Analog throttle (a PC input feature): negative means none, and the game keeps its own speed.
    float rs64_throttle_live(void) { return -1.0f; }
    float rs64_throttle_cruise_live(void) { return -1.0f; }

    // PC window controls and touch layout; the Switch build has no desktop window.
    int rs64_get_fullscreen(void) { return 1; }
    void rs64_set_fullscreen(int) {}
    void rs64_toggle_fullscreen(void) {}
    void rs64_touch_layout_request(void) {}
}

// Quit from the game's own menu (PC: closes the window); the Switch build quits through ultramodern.
namespace ultramodern { void quit(); }
extern "C" void rs64_menu_request_quit(void) { ultramodern::quit(); }

void rs64_renderdoc_init() {}
bool rs64_renderdoc_active() { return false; }
void rs64_renderdoc_trigger(uint32_t) {}
void rs64_renderdoc_poll() {}
std::string rs64_renderdoc_last_capture() { return {}; }
std::string rs64_clock_label() { return {}; }

// Throttle hook bodies call into src/input/input_host.cpp on PC; without an analog throttle they keep the game's value.
extern "C" float rs64_throttle_hook(uint8_t* rdram, float target, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, float, float) {
    (void)rdram;
    return target;
}

// PC CLI/log helpers: the Switch build has no command line or Downloads folder.
namespace rs64::cli {
    void set_env(const char* name, const char* value) { setenv(name, value, 1); }
    void save_log() {}
    const char* save_log_status() { return ""; }
}

// RecompLauncher achievements channel: not used on Switch.
namespace rs64::launcher {
    void start() {}
    void frame_tick() {}
    void event(const std::string&, bool) {}
    void board(int, int) {}
    void save_loaded() {}
    void casual(const std::string&) {}
    bool quiet() { return false; }
}

// Discord Rich Presence and RenderDoc capture are PC-only.
namespace rs64::discord { void poll(const uint8_t*) {} }
namespace rs64::crash { void log_suppressed() {} }
