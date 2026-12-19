// Switch compatibility layer between the older 1.0.1 game hooks and the newer RT64 fork.
// Features the older port does not use return their disabled/default values:
// no VR session, no OpenXR, no static terrain pass, no PC input shortcuts, no touch menu.
#include <cstdint>
#include <string>

#include <switch.h>

#include "hle/rt64_rs64_vr.h"
#include "input/touch_menu.h"
#include "render/rt64_raster_shader.h"

extern "C" {
    // ---- RT64 host input/flags ----
    int rs64_static_terrain_mode(void) { return 0; }
    int rs64_terrain_fog_clip(void) { return 0; }
    int rs64_terrain_tessellation(void) { return 0; }
    int rs64_terrain_textures(uint32_t, const uint8_t**, uint32_t*, const uint8_t**, uint32_t*) { return 0; }
    int rs64_level_sun_color(uint32_t, float* rgb) { if (rgb) rgb[0] = rgb[1] = rgb[2] = 0.0f; return 0; }
    float rs64_fog_dist(void) { return 1.0f; }
    float rs64_fog_tail_end(void) { return 0.0f; }
    uint32_t rs64_level_fog_rgb(void) { return 0; }
    int rs64_level_has_clouds(void) { return 0; }
    int rs64_crawl_playing(void) { return 0; }
    int rs64_credits_active(void) { return 0; }
    int rs64_demo_interpolating(void) { return 0; }
    int rs64_game_paused(void) { return 0; }
    int rs64_dev_shortcut(int) { return -1; }

    // ---- ultramodern hooks the older runtime does not provide ----
    void rs64_gfx_complete_early(void) {}
    uint64_t rs64_vsync_count(void) { return 0; }
    void rs64_vsync_wait(uint64_t) {}
    uint32_t rs64_vi_rate(void) { return 60; }

    // ---- VR: flat build, no OpenXR ----
    int rs64_vr_session(void) { return 0; }
    int rs64_vr_active(void) { return 0; }
    int rs64_vr_cockpit_view(void) { return 0; }
    int rs64_vr_fake_head(rs64vr::Pose*) { return 0; }
    int rs64_mod_camera_view_on(void) { return 0; }
    int rs64_vr_hud_quads(void) { return 0; }
    int rs64_vr_menu_tree(void) { return -1; }
    uint32_t rs64_vr_target_rate(void) { return 0; }
    void rs64_vr_eye_size(uint32_t* width, uint32_t* height) {
        if (width) *width = 0;
        if (height) *height = 0;
    }
    float rs64_vr_units_per_meter(void) { return 12.0f; }
    int rs64_vr_locate(uint32_t, rs64vr::EyeViews* out) {
        if (out) out->valid = false;
        return 0;
    }
    int rs64_vr_begin_frame(void) { return -1; }
    plume::RenderTexture* rs64_vr_acquire_eye(int, uint32_t*, uint32_t*) { return nullptr; }
    void rs64_vr_end_frame(const rs64vr::EyeViews*) {}
    int rs64_vr_has_screen(void) { return 0; }
    plume::RenderTexture* rs64_vr_acquire_screen(uint32_t*, uint32_t*) { return nullptr; }
    void rs64_vr_end_frame_screen(void) {}
    void rs64_vr_set_brightness(float) {}
    int rs64_vr_hands_frame(rs64vr::EyeViews*, rs64vr::Pose*, int*) { return 0; }
    int rs64_vr_hand_model(int, const float**, uint32_t*) { return 0; }
    plume::RenderTexture* rs64_vr_acquire_hands(int, uint32_t*, uint32_t*) { return nullptr; }

    // ---- Switch platform stubs ----
    void RexSwitchPerfPresentQuiesce(NWindow*) {}
    void* dlsym(void*, const char*) { return nullptr; }
}

// The inspector's shader-text path is not built on Switch (deko3d uses generated blobs).
namespace RT64 {
    RasterShaderText RasterShader::generateShaderText(const ShaderDescription&, bool) {
        return {};
    }
}

// Touches/stylus UI is off on Switch; only the navigation diagnostics call these.
namespace rs64::touch {
    bool read_paused(const uint8_t*) { return false; }
    bool pause_set_entry(uint8_t*, int) { return false; }
    int pause_submenu(const uint8_t*) { return -1; }
    int pause_entry(const uint8_t*) { return -1; }
    int pause_find_entry(const uint8_t*, int, uint16_t) { return -1; }
    std::string describe_pause_records(const uint8_t*, int) { return {}; }
    std::string describe_pause(const uint8_t*) { return {}; }
}
