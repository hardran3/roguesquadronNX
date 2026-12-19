// Switch stubs for PC-only or optional game features that the Switch build does not compile in.
// Shared sources provide the RT64 host hooks, the flat VR stubs and the normal game hooks.
#include <cstdint>
#include <string>

#include <switch.h>

#include "input/touch_menu.h"
#include "render/rt64_raster_shader.h"

extern "C" {
    // ---- ultramodern hooks the Switch build does not provide ----
    void rs64_gfx_complete_early(void) {}
    uint64_t rs64_vsync_count(void) { return 0; }
    void rs64_vsync_wait(uint64_t) {}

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
