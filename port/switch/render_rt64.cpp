// Switch entry point for RT64's renderer context (src/video/rt64_render_context.cpp).
// RT64 draws with deko3d through plume; the context itself handles the game's RT64
// hooks, VI fixes and present path. This file only hands RDRAM to the Switch tools.
#include <atomic>
#include <cstdint>
#include <memory>

#include "nx_cheats.h"
#include "nx_ram.h"
#include "ultramodern/renderer_context.hpp"
#include "video/rt64_render_context.h"

// Main heartbeat (main_switch.cpp): RT64 submits on the graphics thread, so the stage
// counter is left at 0 until a renderer-specific stage is added.
extern "C" { std::atomic<int> cvnx_gfx_stage{0}; }

// NX Options has no deko3d overlay yet. The pad stays with the game, and the menu
// request hooks stay available to the Win/GL code that is not built on Switch.
bool cvnx_menu_owns_pad() {
    return false;
}

extern "C" void cvnx_menu_on_swap(int, int) {}
extern "C" void cvnx_menu_request_restart() {}

std::unique_ptr<ultramodern::renderer::RendererContext> cvnx_create_render_context(
    uint8_t* rdram, ultramodern::renderer::WindowHandle window_handle, bool) {
    nx::cheats::set_rdram(rdram);
    nx::ram::base = rdram;
    return recomp::create_render_context(rdram, window_handle, false);
}
