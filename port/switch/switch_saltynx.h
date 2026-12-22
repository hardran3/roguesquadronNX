// SaltyNX shared memory support for the console FPS monitor/graph (Status Monitor Overlay, Horizon OC Monitor)
// and ReverseNX-RT (handheld/docked mode chosen in its overlay).
// SaltyNX does not inject into homebrew (.nro), so the port writes the NX-FPS and NXRT blocks itself.
#pragma once

#include <cstdint>

namespace switch_saltynx {
    struct Status {
        bool connected = false;
        bool fps_block = false;
        bool reverse_block = false;
        bool reverse_controls = false;
        uint32_t render_width = 0;
        uint32_t render_height = 0;
        uint32_t output_width = 0;
        uint32_t output_height = 0;
    };

    // Latest sizes and SaltyNX block state, for logs. Safe to call from any thread.
    Status GetStatus();

    // Connect to SaltyNX and set up the FPS and ReverseNX-RT blocks. Call from one thread (the heartbeat thread). Safe to retry.
    void Start();

    // Once per second: publish FPS, average FPS, resolution and frame count; follow the docked/handheld mode for
    // output size; retry Start() when needed.
    void Tick();

    // True when the port should treat the console as docked: the ReverseNX-RT mode when the overlay controls it,
    // otherwise real_docked. Does not write shared memory; Tick() keeps the ReverseNX-RT block alive.
    bool IsDocked(bool real_docked);

    // Once per presented frame with the rendered frame size (the RT64 render target, before upscale).
    void Rendered(uint32_t width, uint32_t height);

    // Once per presented frame with the output size. Writes to mapped memory only: no system calls.
    void Heartbeat(uint32_t width, uint32_t height);
}

// Serializes the port's own use of the 'sm' service with the brief release of 'sm' used to open a SaltyNX session.
extern "C" void cvnx_sm_lock();
extern "C" void cvnx_sm_unlock();

// Called from plume's deko3d present path (RT64 present thread).
extern "C" void CvnxSaltyNxPresent(uint32_t width, uint32_t height);

// Called from RT64's present queue (Switch build) with the rendered frame size, before present.
extern "C" void CvnxSaltyNxRendered(uint32_t width, uint32_t height);
