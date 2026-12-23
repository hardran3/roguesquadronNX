// Switch entry point for Rogue Squadron 64 Recompiled. Mirrors src/main/main.cpp without the PC frontend
// (RT64, ImGui panels, touch, file dialogs): the game boots straight from the ROM placed in sdmc:/switch/rs64recomp/.
// Based on DK64Recomp-NX by Trinalord777 (switch/main_switch.cpp).
#include "rdram_dirty.h"
#include <algorithm>
#include <atomic>
#include <thread>
#include <array>
#include <cctype>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <malloc.h>
#include <span>
#include <stdexcept>
#include <string>
#include <exception>
#include <vector>

#include <unistd.h>

#include <SDL.h>
#include <switch.h>

#include "audio/audio.h"
#include "game/hook_helpers.h"
#include "game/upstream_compat.h"
#include "game/menus/menu_config.h"
#include "util/debug_logs.h"
#include "nx_cheats.h"
#include "nx_settings.h"
#include "pgo_switch.h"
#include "ram_log_switch.h"
#include "switch_paths.h"
#include "switch_saltynx.h"
#include "librecomp/game.hpp"
#include "librecomp/overlays.hpp"
#include "librecomp/rsp.hpp"
#include "recompinput/recompinput.h"
#include "recompui/recompui.h"
#include "ultramodern/config.hpp"
#include "ultramodern/renderer_context.hpp"
#include "ultramodern/ultramodern.hpp"

extern "C" {
    extern std::atomic<uint32_t> cvnx_hb_gfx_submit, cvnx_hb_gfx_parsed, cvnx_hb_sp_submit, cvnx_hb_sp_done, cvnx_hb_vi, cvnx_hb_screen;
    extern std::atomic<int> cvnx_gfx_stage;
}


SDL_Window* cvnx_window = nullptr;
const char* cvnx_game_title = "Rogue Squadron 64 Recompiled";
const char* cvnx_mod_game_id = "rs64";

// nvdrv keeps the bookkeeping of every GPU allocation (mesa makes one nvMapCreate per texture) in the transfer memory
// libnx hands it at startup: 8 MiB by default (a weak symbol). Measured on the console, uploads start failing with
// GL_OUT_OF_MEMORY near 5,000 live textures; GLideN64 caches up to 8,000, so a long session ended in black and noisy
// textures until a restart. 32 MiB holds about 20,000 allocations.
extern "C" u32 __nx_nv_transfermem_size;
u32 __nx_nv_transfermem_size = 32 * 1024 * 1024;

void cvnx_input_handle_event(const SDL_Event& event);
extern "C" void rs64_switch_rumble(float lo, float hi, bool on);
void cvnx_perf_start();
void cvnx_perf_update();
void cvnx_perf_stop();
extern "C" void cvnx_jit_close();
extern "C" void cvnx_window_set_size(int width, int height);  // window_switch.c
#ifdef CVNX_REMOTE
void cvnx_remote_start();
void cvnx_remote_stop();
extern "C" void cvnx_trace(const char* what);
#endif
bool cvnx_get_input(int controller_num, uint16_t* buttons, float* x, float* y);
ultramodern::input::connected_device_info_t cvnx_get_connected_device_info(int controller_num);
std::unique_ptr<ultramodern::renderer::RendererContext> cvnx_create_render_context(
    uint8_t* rdram, ultramodern::renderer::WindowHandle window_handle, bool developer_mode);

extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);
gpr get_entrypoint_address();
void rs64_register_overlays();
const char* const* rs64_register_patches();
void rs64_register_mod_events(const char* const* patch_events);
extern "C" volatile uint8_t* volatile g_recomp_rdram_for_wp_raw;
extern "C" void rs64_asset_overrides_init();
extern "C" void rs64_camera_shots_init();
extern "C" void rs64_mod_levels_init();
extern "C" void rs64_ships_init();
extern "C" void rs64_menu_config_init(void);
extern "C" void cvnx_switch_input_init();
extern "C" void rs64_switch_prepare_settings(void);
void rs64_queue_light_presets();

// As src/main/main.cpp: the game's hooks find RDRAM through this global, and the asset tables load first.
extern "C" void rs64_entrypoint_with_rdram_capture(uint8_t* rdram, recomp_context* ctx) {
    g_recomp_rdram_for_wp_raw = rdram;
    rs64_asset_overrides_init();
    rs64_camera_shots_init();
    rs64_mod_levels_init();
    rs64_ships_init();
    recomp_entrypoint(rdram, ctx);
}

// Milliseconds since the console booted, for the start-up timeline in the log (also core_switch.cpp).
extern "C" unsigned long long cvnx_ms_since_boot() { return armTicksToNs(armGetSystemTick()) / 1000000; }

namespace {
    const std::filesystem::path DATA_DIR = "sdmc:/switch/rs64recomp";
    std::u8string GAME_ID = u8"rs64.n64.us.1.0";
    const std::string VERSION_STRING = "1.0.5";
    bool socket_active = false;
    std::atomic<bool> heartbeat_stop{false};
    std::thread heartbeat_thread;

    // With the time since the console booted, to see where the start of the game goes.
    void step(const char* what) {
#ifndef RS64_RELEASE
        printf("[CVNX] step: %s (%llu ms)\n", what, cvnx_ms_since_boot());
#else
        (void)what;
#endif
    }

    // Move a legacy file from the SD root into its folder. Existing files in the folder win.
    void move_legacy_file(const std::filesystem::path& from, const std::filesystem::path& to) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(from, ec)) return;
        if (std::filesystem::exists(to, ec)) return;
        std::filesystem::rename(from, to, ec);
    }

    // First-run layout: settings go to config/, logs to logs/. Root files from older builds are moved once.
    void migrate_data_layout() {
        std::error_code ec;
        const std::filesystem::path root = rs64::switchpaths::kRoot;
        const std::filesystem::path config_dir = rs64::switchpaths::kConfigDir;
        const std::filesystem::path logs_dir = rs64::switchpaths::kLogsDir;
        std::filesystem::create_directories(config_dir, ec);
        std::filesystem::create_directories(logs_dir, ec);
        for (const char* name : { "roguesq_video.json", "roguesq_env.txt", "nx_options.txt", "cheats.cht", "cheats_enabled.txt",
                                  "mods.json", "roguesq_input.json" }) {
            move_legacy_file(root / name, config_dir / name);
        }
        for (const char* name : { "rs64recomp.log", "rs64recomp.err.log", "rs64recomp.prev.log", "rs64recomp.err.prev.log",
                                  "rs64recomp.crash.log", "missing_shader_combos.txt" }) {
            move_legacy_file(root / name, logs_dir / name);
        }
    }

    [[noreturn]] void log_terminate() {
        try {
            if (auto current = std::current_exception()) std::rethrow_exception(current);
            fprintf(stderr, "[CVNX] std::terminate without an active exception\n");
        } catch (const std::exception& e) {
            fprintf(stderr, "[CVNX] uncaught exception: %s\n", e.what());
        } catch (...) {
            fprintf(stderr, "[CVNX] uncaught non-standard exception\n");
        }
        // abort() ends in an Atmosphère fatal screen that needs a reboot; end the process instead.
        fflush(nullptr);
#ifdef RS64_RAM_LOG
        rs64::ramlog::finish();
#endif
        svcExitProcess();
    }

    void init_logging() {
        const std::filesystem::path log_dir = rs64::switchpaths::kLogsDir;
        std::filesystem::create_directories(log_dir);
        socketInitializeDefault();
        socket_active = true;
        if (nxlinkStdio() >= 0) {
            setvbuf(stdout, nullptr, _IONBF, 0);
            setvbuf(stderr, nullptr, _IONBF, 0);
            return;
        }
#ifndef CVNX_REMOTE
        socketExit();
        socket_active = false;
#endif
        // Launched from hbmenu: keep a log on the SD card instead.
        const std::string log_path = (log_dir / "rs64recomp.log").string();
        // The previous run's log survives one launch: after a crash, relaunching would otherwise erase its trace.
        const std::string previous_path = (log_dir / "rs64recomp.prev.log").string();
        std::remove(previous_path.c_str());
        std::rename(log_path.c_str(), previous_path.c_str());
        // stderr gets its own file: Horizon's file system refuses a second write handle on an open file, so a stderr
        // reopened onto the log was closed and everything printed to it was lost.
        const std::string err_path = (log_dir / "rs64recomp.err.log").string();
        const std::string err_previous_path = (log_dir / "rs64recomp.err.prev.log").string();
        std::remove(err_previous_path.c_str());
        std::rename(err_path.c_str(), err_previous_path.c_str());
        freopen(log_path.c_str(), "w", stdout);
        freopen(err_path.c_str(), "w", stderr);
        // SD-card writes are slow (~4.5 ms for one line). Buffer the logs and let the heartbeat flush them once a
        // second, so a profiled frame does not pay a card write for every log line.
        static char out_buf[1 << 16], err_buf[1 << 16];
        setvbuf(stdout, out_buf, _IOFBF, sizeof out_buf);
        setvbuf(stderr, err_buf, _IOFBF, sizeof err_buf);
#ifdef RS64_RAM_LOG
        // Keep the app logs in RAM. Write them to the card at 120 s and on exit.
        rs64::ramlog::begin();
#endif
    }

    // Flushes the buffered logs once a second. A heartbeat line every 3 s for the first 90 s, then every 30 s:
    // runtime progress counters, to tell where a hang sits.
    void start_heartbeat() {
        heartbeat_stop.store(false);
        heartbeat_thread = std::thread([] {
            switch_saltynx::Start();
            for (int i = 0; !heartbeat_stop.load(); i++) {
                for (int slice = 0; slice < 10 && !heartbeat_stop.load(); ++slice) {
                    svcSleepThread(100000000ULL);
                }
                if (heartbeat_stop.load()) break;
                switch_saltynx::Tick();
                fflush(stdout);
                fflush(stderr);
#ifdef RS64_RAM_LOG
                rs64::ramlog::maybe_dump();
#endif
#ifndef RS64_RELEASE
                if ((i < 90 && (i % 3) == 2) || ((i >= 90) && (i % 30) == 29)) {
                    printf("[CVNX] hb %llu ms: gfx %u/%u, rsp %u/%u, vi %u, screen %u, gfx stage %d\n", cvnx_ms_since_boot(),
                           cvnx_hb_gfx_submit.load(), cvnx_hb_gfx_parsed.load(), cvnx_hb_sp_submit.load(), cvnx_hb_sp_done.load(),
                           cvnx_hb_vi.load(), cvnx_hb_screen.load(), cvnx_gfx_stage.load());
                    fflush(stdout);
                }
#endif
            }
        });
    }

    void stop_heartbeat() {
        heartbeat_stop.store(true);
        if (heartbeat_thread.joinable()) {
            heartbeat_thread.join();
        }
    }

    bool is_rom_extension(std::string ext) {
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
        return ext == ".z64" || ext == ".n64" || ext == ".v64";
    }

    // librecomp keeps a validated, byteswapped copy in its config folder. On first boot, import
    // whichever dump the user dropped next to it.
    bool ensure_rom() {
        recomp::check_all_stored_roms();
        if (recomp::is_rom_valid(GAME_ID)) {
            return true;
        }
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(DATA_DIR, ec)) {
            if (!entry.is_regular_file() || !is_rom_extension(entry.path().extension().string())) {
                continue;
            }
            auto result = recomp::select_rom(entry.path(), GAME_ID);
            printf("[CVNX] ROM %s -> validation %d\n", entry.path().c_str(), static_cast<int>(result));
            if (result == recomp::RomValidationError::Good) {
                return true;
            }
        }
        ultramodern::error_handling::message_box(
            "No valid Star Wars: Rogue Squadron ROM found.\n"
            "Copy your USA v1.0 dump (.z64/.n64/.v64) to sdmc:/switch/rs64recomp/");
        return false;
    }

    // Original framerate. RT64 reads aspect ratio and HUD placement from roguesq_video.json; these values keep the legacy renderer config at the Switch default.
    void set_switch_graphics_config() {
        ultramodern::renderer::GraphicsConfig config{};
        config.developer_mode = false;
        config.res_option = ultramodern::renderer::Resolution::Original;
        config.wm_option = ultramodern::renderer::WindowMode::Fullscreen;
        config.hr_option = ultramodern::renderer::HUDRatioMode::Full;
        config.api_option = ultramodern::renderer::GraphicsApi::Auto;
        config.ar_option = ultramodern::renderer::AspectRatio::Expand;
        config.msaa_option = ultramodern::renderer::Antialiasing::None;
        config.rr_option = ultramodern::renderer::RefreshRate::Original;
        config.hpfb_option = ultramodern::renderer::HighPrecisionFramebuffer::Off;
        config.rr_manual_value = 30;
        config.ds_option = 1;
        ultramodern::renderer::set_graphics_config(config);
    }

    ultramodern::gfx_callbacks_t::gfx_data_t create_gfx() {
        SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC) != 0) {
            fprintf(stderr, "[CVNX] SDL_Init failed: %s\n", SDL_GetError());
        }
        return {};
    }

    // deko3d draws to the default NWindow (RT64 takes it directly). SDL's Switch video driver puts an EGL
    // surface on that same NWindow in SDL_CreateWindow, so deko3d can no longer make its swapchain there
    // (dkSwapchainCreate failed at startup). SDL stays for input and events only; no SDL window is made.
    ultramodern::renderer::WindowHandle create_window(ultramodern::gfx_callbacks_t::gfx_data_t) {
        step("create window");
        // Output follows the effective mode: 1280x720 handheld, 1920x1080 docked (Tick resizes live).
        const bool docked = switch_saltynx::IsDocked(appletGetOperationMode() == AppletOperationMode_Console);
        cvnx_window_set_size(docked ? 1920 : 1280, docked ? 1080 : 720);
        cvnx_window = nullptr;
        step("window ready (default NWindow)");
        return nullptr;
    }

    void update_gfx(void*) {
        // Build the menu config once mods are scanned (first frame, as on PC), not before recomp::start.
        static bool s_cfg = false;
        if (!s_cfg) {
            s_cfg = true;
            rs64_menu_config_init();
            cvnx_switch_input_init();
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                ultramodern::quit();
            }
            cvnx_input_handle_event(event);
        }
        // No NX Options overlay is drawn on the deko3d path; the cheat list still applies
        // from the game's frame loop, as it did from the old swap hook.
        nx::cheats::apply();
        cvnx_perf_update();
    }

    std::string get_game_thread_name(const OSThread* t) {
        switch (t->id) {
            case 1: return "Game Thread IDLE";
            case 3: return "Game Thread MAIN";
            case 4: return "Game Thread EEPROM";
            case 5: return "Game Thread SCHED";
            case 10: return "Game Thread AUDIOMGR";
            case 18: return "Game Thread DMAMGR";
            default: return "Game Thread " + std::to_string(t->id);
        }
    }

    // Once per host VI: the game's own hooks count VIs (g_vi_tick) to pace their waits.
    void vi_callback() {
        g_vi_tick = g_vi_tick + 1;
    }
}

#define REGISTER_FUNC(name) recomp::overlays::register_base_export(#name, name)

// The .nro's path, for Restart Game (nx_menu.cpp).
const char* cvnx_program_path = nullptr;

extern "C" void cvnx_track_thread(const char* name);
extern "C" void cvnx_crash_log_open(const char* path);  // crash_switch.c

// One-time release startup block: build flags, console, SaltyNX, video sizes/config and memory.
// Returns 0 until the first frame has reported the rendered and output sizes.
extern "C" int rs64_switch_try_startup_report(const char* cfg_line) {
    const switch_saltynx::Status sx = switch_saltynx::GetStatus();
    if (sx.render_width == 0 || sx.render_height == 0 || sx.output_width == 0 || sx.output_height == 0) return 0;

#ifndef RS64_VERSION_STRING
#define RS64_VERSION_STRING "1.0.5-switch"
#endif
#ifndef RS64_GIT_COMMIT
#define RS64_GIT_COMMIT "unknown"
#endif
#ifndef RS64_PGO_MODE
#define RS64_PGO_MODE ""
#endif
#ifdef RS64_RELEASE
    const char* mode = "release";
#else
    const char* mode = "dev";
#endif
#ifdef RS64_LTO_ENABLED
    const int lto = 1;
#else
    const int lto = 0;
#endif
    const char* pgo = (RS64_PGO_MODE[0] != '\0') ? RS64_PGO_MODE : "none";
    fprintf(stderr, "[startup] build: version=%s commit=%s mode=%s pgo=%s lto=%d\n", RS64_VERSION_STRING, RS64_GIT_COMMIT,
            mode, pgo, lto);

    const AppletType applet = appletGetAppletType();
    const char* applet_name = "unknown";
    switch (applet) {
    case AppletType_Application: applet_name = "title takeover"; break;
    case AppletType_SystemApplet: applet_name = "system applet"; break;
    case AppletType_LibraryApplet: applet_name = "library applet"; break;
    case AppletType_OverlayApplet: applet_name = "overlay applet"; break;
    case AppletType_SystemApplication: applet_name = "system application"; break;
    default: break;
    }
    const bool real_docked = appletGetOperationMode() == AppletOperationMode_Console;
    const bool docked = switch_saltynx::IsDocked(real_docked);
    const u32 fw = hosversionGet();
    fprintf(stderr, "[startup] console: applet=%s (%d), mode=%s, firmware=%u.%u.%u%s\n", applet_name, static_cast<int>(applet),
            docked ? "docked" : "handheld", HOSVER_MAJOR(fw), HOSVER_MINOR(fw), HOSVER_MICRO(fw),
            hosversionIsAtmosphere() ? " (Atmosphere)" : "");

    fprintf(stderr, "[startup] saltynx: connected=%d fps_block=%d reverse_block=%d reverse_controls=%d\n",
            sx.connected ? 1 : 0, sx.fps_block ? 1 : 0, sx.reverse_block ? 1 : 0, sx.reverse_controls ? 1 : 0);
    fprintf(stderr, "[startup] video: rendered %ux%u, output %ux%u\n", sx.render_width, sx.render_height, sx.output_width,
            sx.output_height);
    fprintf(stderr, "[startup] config:%s\n", cfg_line);

    const struct mallinfo heap = mallinfo();
    u64 total = 0, used = 0;
    svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    const unsigned long long process_free = total > used ? total - used : 0;
    fprintf(stderr, "[startup] memory: heap %llu MB free, process %llu MB unused\n",
            static_cast<unsigned long long>(heap.fordblks >> 20), process_free >> 20);
    fflush(stderr);
    return 1;
}

// Release builds skip diagnostic switches from the test file, so logging stays off.
// Gameplay and speed switches still work; exact names bypass the diagnostic test.
static bool env_switch_allowed(const char* name) {
#ifdef RS64_RELEASE
    static const char* const kAllowed[] = {
        "ROGUESQ_LIVE_STATUS",
        "ROGUESQ_FB_CHECK_RAM",
        "ROGUESQ_RDRAM_DIRTY",
        "ROGUESQ_F5_STATIC_TERRAIN",
        "ROGUESQ_F5_STATIC_TERRAIN_SUB",
        "ROGUESQ_F5_STATIC_TERRAIN_LOD_NEAR",
        "ROGUESQ_F5_STATIC_TERRAIN_LOD_MAX",
        "ROGUESQ_F5_STATIC_TERRAIN_SMOOTH",
        "ROGUESQ_THREE_POINT",
        "ROGUESQ_TEX_CACHE_ENTRIES",
        "ROGUESQ_FACE_FAST",
        "ROGUESQ_VIDEO_CONFIG",
        "ROGUESQ_FB_CMD_RING",
        "ROGUESQ_FB_CMD_RING_SLOTS",
        // Opt-in profiling for release builds (all off unless set in roguesq_env.txt).
        "ROGUESQ_LOG_FRAME_PROFILE",
        "ROGUESQ_LOG_WALK_PROFILE",
        "ROGUESQ_LOG_FACE_PROF",
        "ROGUESQ_LOG_FULLSYNC_PROFILE",
        "ROGUESQ_LOG_GPU_WAIT",
        "ROGUESQ_LOG_GPU_PASS",
        "ROGUESQ_LOG_RT_TIMING",
        "ROGUESQ_LOG_F5_PROFILE",
        "ROGUESQ_LOG_FACE_FAST"
    };
    for (const char* allowed : kAllowed) {
        if (std::strcmp(name, allowed) == 0) return true;
    }
    static const char* const kBlocked[] = {
        "LOG", "DEBUG", "DBG", "DIAG", "DUMP", "TRACE", "PROF", "CHECK", "VERIFY", "WATCH", "TRAP", "SCREENSHOT", "RENDERDOC", "TEST", "LS_"
    };
    for (const char* part : kBlocked) {
        if (std::strstr(name, part) != nullptr) return false;
    }
#else
    (void)name;
#endif
    return true;
}

// Optional Switch switches: sdmc:/switch/rs64recomp/config/roguesq_env.txt, one NAME=VALUE per line
// (same format as the Android host's file). '#' starts a comment line. Read before RT64 starts.
static void load_switch_env_file() {
    FILE* f = std::fopen(rs64::switchpaths::kEnvFile, "r");
    if (f == nullptr) {
        return;
    }
    char line[512];
    while (std::fgets(line, sizeof(line), f) != nullptr) {
        char* p = line;
        while ((*p == ' ') || (*p == '\t')) {
            p++;
        }
        if ((*p == '\0') || (*p == '\n') || (*p == '\r') || (*p == '#')) {
            continue;
        }
        char* eq = std::strchr(p, '=');
        if (eq == nullptr) {
            continue;
        }
        *eq = '\0';
        char* nameEnd = eq;
        while ((nameEnd > p) && ((nameEnd[-1] == ' ') || (nameEnd[-1] == '\t'))) {
            nameEnd--;
        }
        *nameEnd = '\0';
        char* val = eq + 1;
        while ((*val == ' ') || (*val == '\t')) {
            val++;
        }
        char* lineEnd = std::strpbrk(val, "\r\n");
        if (lineEnd != nullptr) {
            *lineEnd = '\0';
        }
        if (*p != '\0' && env_switch_allowed(p)) {
            setenv(p, val, 1);
        }
    }
    std::fclose(f);
}

int main(int argc, char** argv) {
#ifdef CVNX_REMOTE
    cvnx_trace("main: start");
#endif
    if (argc > 0) cvnx_program_path = argv[0];
    std::set_terminate(log_terminate);
    migrate_data_layout();
    init_logging();
    load_switch_env_file();
    rs64_rdram_dirty_init();
    // Baseline benchmark: only the per-second frameprof fps line is on (one buffered line per second).
    // All other profiling switches are off by default: ROGUESQ_LOG_GPU_PASS, ROGUESQ_LOG_FULLSYNC_PROFILE,
    // ROGUESQ_LOG_GPU_WAIT, ROGUESQ_LOG_RT_TIMING, ROGUESQ_LOG_SWAPCHAIN, ROGUESQ_LOG_WALK_PROFILE,
    // ROGUESQ_LOG_RIPROF, ROGUESQ_LOG_TPROF, ROGUESQ_LOG_F5_PROFILE.
#ifndef RS64_RELEASE
    setenv("ROGUESQ_LOG_FRAME_PROFILE", "1", 1);
#endif
#ifdef RS64_HEAVY_DIAG
    // Heavy diagnostic build (RAM logs): attribute the slow walk from opcodes down to fullSync and GPU wait.
    // overwrite=0: an explicit NAME=0 line in roguesq_env.txt disables a switch for a clean-cost run.
    setenv("ROGUESQ_LOG_WALK_PROFILE", "1", 0);
    // Grid measurement run: RIPROF costs 5 clock reads per triangle and TPROF clocks tile hashing.
    // setenv("ROGUESQ_LOG_RIPROF", "1", 1);
    setenv("ROGUESQ_LOG_FULLSYNC_PROFILE", "1", 0);
    setenv("ROGUESQ_LOG_F5_PROFILE", "1", 0);
    setenv("ROGUESQ_LOG_GPU_WAIT", "1", 0);
    setenv("ROGUESQ_LOG_GPU_PASS", "1", 0);
    // Finer draw-pass split: tris/rects/other/emissive/terrain + shadow trace/temporal/blur, fog, lights, mirror, MSAA.
    setenv("ROGUESQ_LOG_RT_TIMING", "1", 0);
    setenv("ROGUESQ_LOG_TPROF", "1", 0);
#endif
    // Run 26: skip the native-resolution render pass (write-back is off).
    setenv("ROGUESQ_SKIP_NATIVE_RENDER", "1", 1);
    cvnx_crash_log_open("/switch/rs64recomp/logs/rs64recomp.crash.log");
    cvnx_track_thread("Main");
    rs64::pgo::start();
    printf("[CVNX] Rogue Squadron 64 Recompiled %s for Switch, applet type %d (%llu ms)\n", VERSION_STRING.c_str(),
           static_cast<int>(appletGetAppletType()), cvnx_ms_since_boot());
    nx::load();
    rs64_switch_prepare_settings();
    nx::cheats::load();
    cvnx_perf_start();
    start_heartbeat();
#ifdef CVNX_REMOTE
    cvnx_remote_start();
#endif

    recomp::Version project_version{};
    recomp::Version::from_string(VERSION_STRING, project_version);

    step("audio init");
    SDL_InitSubSystem(SDL_INIT_AUDIO);

    step("register game");
    recomp::register_config_path(DATA_DIR);

    recomp::GameEntry game{
        .rom_hash = 0x6B66A44153594DEAULL,
        .internal_name = "ROGUE SQUADRON",
        .game_id = GAME_ID,
        .mod_game_id = "rs64",
        .save_type = recomp::SaveType::Eep4k,
        .is_enabled = true,
        .entrypoint_address = get_entrypoint_address(),
        .entrypoint = rs64_entrypoint_with_rdram_capture,
    };
    rs64_register_overlays();
    rs64_register_mod_events(rs64_register_patches());
    recomp::register_game(game);
    set_switch_graphics_config();
    step("rom check");

    if (!ensure_rom()) {
        stop_heartbeat();
        fflush(nullptr);
#ifdef RS64_RAM_LOG
        rs64::ramlog::finish();
#endif
        rs64::pgo::stop();
        return EXIT_FAILURE;
    }
    rs64::menucfg::apply_pending_mods();

    // The game starts once the renderer is up (gfx_init_callback), as on PC.
    (void)argc;
    (void)argv;
    step("recomp::start");
    recomp::start(recomp::Configuration{
        .project_version = project_version,
        .window_handle = {},
        .rsp_callbacks = {
            .get_rsp_microcode = rs64::audio::get_rsp_microcode,
        },
        .renderer_callbacks = {
            .create_render_context = cvnx_create_render_context,
        },
        .audio_callbacks = {
            .queue_samples = rs64::audio::queue_samples,
            .get_frames_remaining = rs64::audio::get_frames_remaining,
            .set_frequency = rs64::audio::set_frequency,
        },
        .input_callbacks = {
            .poll_input = recompinput::poll_inputs,
            .get_input = cvnx_get_input,
            .set_rumble = recompinput::set_rumble,
            .get_connected_device_info = cvnx_get_connected_device_info,
        },
        .gfx_callbacks = {
            .create_gfx = create_gfx,
            .create_window = create_window,
            .update_gfx = update_gfx,
        },
        .events_callbacks = {
            .vi_callback = [] {
                vi_callback();
            },
            .gfx_init_callback = [] {
                if (recomp::is_rom_valid(GAME_ID)) {
                    recomp::start_game(GAME_ID);
                    rs64_queue_light_presets();
                }
            },
        },
        .error_handling_callbacks = {
            .message_box = recompui::message_box,
        },
        .threads_callbacks = {
            .get_game_thread_name = get_game_thread_name,
        },
        .message_queue_control = {},
    });
    step("recomp::start returned");
    // Stop the pad motor before the process goes away.
    rs64_switch_rumble(0.0f, 0.0f, false);
    stop_heartbeat();
#ifdef CVNX_REMOTE
    cvnx_remote_stop();
#endif
    // The homebrew loader reuses this process: threads left running would execute unmapped code, and their stacks
    // (like the mods' code memory) would keep pages of the heap the next .nro gets.
    const int threads_left = ultramodern::stop_game_threads();
    printf("[CVNX] game threads stopped, %d left\n", threads_left);
    cvnx_jit_close();
    cvnx_perf_stop();
    step("SDL_Quit");
    SDL_Quit();
    if (socket_active) {
        socketExit();
        socket_active = false;
    }
    step("back to the loader");
    // Flush the PGO stream after the game threads stopped so the final dump has the whole session.
    rs64::pgo::stop();
    // Everything that has to stop is stopped above; the loader reclaims the rest. _exit skips the global C++
    // destructors, which may wait on threads that are gone, and still runs libnx's cleanup before returning to the
    // loader (which then starts the .nro again after Restart Game).
    fflush(nullptr);
#ifdef RS64_RAM_LOG
    rs64::ramlog::finish();
#endif
#ifdef CVNX_REMOTE
    cvnx_trace("main: _exit");
#endif
    if (threads_left > 0) {
        // Going back to the loader would crash: end the whole process instead (no restart).
        svcExitProcess();
    }
    _exit(EXIT_SUCCESS);
}
