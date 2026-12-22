// Publish FPS and resolution where the console overlays read them (Status Monitor Overlay and forks such as
// Horizon OC Monitor). The overlays do not measure FPS: NX-FPS, a plugin inside SaltyNX, writes a 174-byte
// block into a 4 KB shared page. SaltyNX cannot inject into homebrew, so this port writes that block itself.
//
// References: masagrator/SaltyNX, masagrator/Status-Monitor-Overlay (source/Utils.hpp), masagrator/ReverseNX-RT,
// StevensND/nfsmw-nx docs/console-overlays.md and extras/saltynx-template. Connection/session handling is
// adapted from renut's switch_saltynx.cpp (GPL-3.0).
//
// Without SaltyNX this does nothing.
#include "switch_saltynx.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>

#include <switch.h>

extern "C" void CvnxSetSwapChainSize(uint32_t width, uint32_t height);  // plume deko3d swapchain

namespace switch_saltynx {
namespace {

constexpr uint32_t kMagicFps = 0x465053;       // "SPF": NX-FPS block
constexpr uint32_t kMagicReverseNx = 0x5452584E;  // "NXRT": ReverseNX-RT block
constexpr size_t kSharedSize = 0x1000;         // SaltyNX maps one page
constexpr uint8_t kApiVulkan = 3;         // 0 unknown, 1 NVN, 2 GL, 3 Vulkan (same value renut uses)
constexpr int kFpsHistory = 10;           // seconds used for the average FPS
constexpr int kDropSmAttempt = 8;         // let SDL/game services finish starting before releasing 'sm:'

// Resolution calls as the overlay reads them: width, height and how many times.
struct ResolutionCalls {
    uint16_t width;
    uint16_t height;
    uint16_t calls;
} __attribute__((packed));

// SaltyNX's struct NxFpsSharedBlock. The overlay checks that it is 174 bytes.
struct BlockFps {
    uint32_t magic;
    uint8_t fps;
    float fps_average;
    bool plugin_active;
    uint8_t fps_blocked;
    uint8_t fps_mode;
    uint8_t zero_sync;
    uint8_t applied_patch;
    uint8_t api;
    uint32_t ticks[10];
    uint8_t buffers;
    uint8_t buffers_set;
    uint8_t buffers_active;
    uint8_t buffers_active_set;
    uint8_t display_sync;
    ResolutionCalls render[8];
    ResolutionCalls viewport[8];
    bool force_refresh_original;
    bool no_force_60_in_base;
    bool force_suspension;
    uint8_t refresh_current;
    float read_per_second;
    uint8_t fps_blocked_base;
    uint64_t frame_number;
    int8_t buffers_expected;
} __attribute__((packed));

static_assert(sizeof(BlockFps) == 174, "the overlay expects 174 bytes");

// ReverseNX-RT's struct Shared (9 bytes): the handheld/docked mode chosen in its overlay.
struct BlockReverseNx {
    uint32_t magic;
    bool is_docked;
    bool def;           // true: controlled by the system; false: the overlay's is_docked rules
    bool plugin_active; // the game has asked for the mode
    uint8_t res;
    bool was_ddr_used;
} __attribute__((packed));
static_assert(sizeof(BlockReverseNx) == 9, "ReverseNX-RT uses 9 bytes");

void Warning(const char* text) { std::fprintf(stderr, "%s\n", text); }
void WarningNum(const char* text, long long number) {
    std::fprintf(stderr, "%s 0x%llX (%lld)\n", text, (unsigned long long)number, number);
}
void WarningTwo(const char* text, long long a, long long b) {
    std::fprintf(stderr, "%s %lld / %lld\n", text, a, b);
}

// Shared state: Start/Tick run on the heartbeat thread; Heartbeat runs on the RT64 present thread.
std::mutex g_sm_mutex;
SharedMemory g_memory{};
bool g_mapped = false;
uint8_t* g_base = nullptr;
size_t g_bytes = 0;
std::atomic<BlockFps*> g_fps{nullptr};
std::atomic<BlockReverseNx*> g_reverse{nullptr};
std::atomic<uint64_t> g_presents{0};  // frames presented since startup
std::atomic<uint32_t> g_width{0};      // output swapchain size
std::atomic<uint32_t> g_height{0};
std::atomic<uint32_t> g_render_width{0};   // RT64 render target size
std::atomic<uint32_t> g_render_height{0};

// Heartbeat thread only.
uint8_t g_last_fps = 0;
float g_last_average = 0.0f;
uint16_t g_last_width = 0;
uint16_t g_last_height = 0;
uint16_t g_last_output_width = 0;
uint16_t g_last_output_height = 0;
uint16_t g_logged_width = 0;
uint16_t g_logged_height = 0;
uint16_t g_logged_output_width = 0;
uint16_t g_logged_output_height = 0;
uint64_t g_last_frames = 0;
bool g_logged_mode_set = false;
bool g_logged_docked = false;
bool g_logged_reverse_controls = false;
uint64_t g_tick_first_attempt = 0;
uint64_t g_start_tick = 0;
uint64_t g_tick_last_update = 0;
uint64_t g_presents_last_update = 0;
double g_fps_history[kFpsHistory] = {};
unsigned g_fps_pos = 0;
unsigned g_fps_count = 0;
int g_attempts = 0;
bool g_warned_published = false;
bool g_warned_connection = false;
bool g_warned_block = false;
bool g_warned_no_site = false;
bool g_warned_no_memory = false;
bool g_warned_first_error = false;
bool g_warned_reverse_block = false;
bool g_warned_reverse_no_site = false;
const BlockFps* g_cleaned_fps = nullptr;

// --- SaltySD IPC (plain CMIF; libnx's serviceDispatch works) ---

Result ReserveMemory(Service* s, uint64_t size, uint64_t* displacement) {
    return serviceDispatchInOut(s, 6, size, *displacement, .in_send_pid = true);
}

Result RequestHandler(Service* s, Handle* output) {
    return serviceDispatch(s, 7, .in_send_pid = true,
                           .out_handle_attrs = {SfOutHandleAttr_HipcCopy}, .out_handles = output);
}

Result Finish(Service* s) {
    const uint64_t zero = 0;
    return serviceDispatchIn(s, 0, zero, .in_send_pid = true);
}

void* SearchMarkIn(uint8_t* base, size_t bytes, uint32_t mark) {
    if (!base) {
        return nullptr;
    }
    for (size_t offset = 0; offset + sizeof(uint32_t) <= bytes; offset += 4) {
        uint32_t read = 0;
        std::memcpy(&read, base + offset, sizeof(read));
        if (read == mark) {
            return base + offset;
        }
    }
    return nullptr;
}

void* SearchMark(uint32_t mark) { return SearchMarkIn(g_base, g_bytes, mark); }

BlockFps* AdoptFps(BlockFps* block) {
    if (block && block != g_cleaned_fps) {
        std::memset(block, 0, sizeof(*block));
        block->magic = kMagicFps;
        g_cleaned_fps = block;
    }
    return block;
}

bool ValidBlock(const BlockFps* block) { return block != nullptr && block->magic == kMagicFps; }

void FillEmptyTicks(BlockFps* block, uint32_t value) {
    for (unsigned i = 0; i < 10; ++i) {
        if (block->ticks[i] == 0) {
            block->ticks[i] = value;
        }
    }
}

void SeedBlock(BlockFps* block) {
    block->plugin_active = true;
    block->api = kApiVulkan;
    block->fps = g_last_fps;
    block->fps_average = g_last_average;
    block->frame_number = g_last_frames;
    if (g_last_width && g_last_height) {
        const uint16_t how_many = g_last_fps ? g_last_fps : uint16_t(1);
        const ResolutionCalls r = {g_last_width, g_last_height, how_many};
        block->render[0] = r;
        block->viewport[0] = r;
    }
    FillEmptyTicks(block, uint32_t(armGetSystemTickFreq() / (g_last_fps ? g_last_fps : 1)));
}

void WarnPublished(const BlockFps* block) {
    if (g_warned_published) {
        return;
    }
    g_warned_published = true;
#ifndef RS64_RELEASE
    const uint64_t freq = armGetSystemTickFreq();
    const double seconds = freq ? double(armGetSystemTick() - g_tick_first_attempt) / double(freq) : 0.0;
    const unsigned displacement =
        g_base ? unsigned(reinterpret_cast<const uint8_t*>(block) - g_base) : 0u;
    std::fprintf(stderr,
                 "[saltynx] PUBLISHED %.2f s after startup: FPS=%u, RES=%ux%u (rendered), output=%ux%u at offset 0x%X\n",
                 seconds, unsigned(g_last_fps), unsigned(g_last_width), unsigned(g_last_height),
                 unsigned(g_last_output_width), unsigned(g_last_output_height), displacement);
#else
    (void)block;
#endif
}

// Log the rendered/output sizes once they are known, and again only when either one changes.
void LogSizes(const BlockFps* block) {
    if (!block || !g_last_width || !g_last_height) {
        return;
    }
    if (!g_warned_published) {
        WarnPublished(block);
    }
#ifndef RS64_RELEASE
    else if (g_last_width != g_logged_width || g_last_height != g_logged_height ||
             g_last_output_width != g_logged_output_width || g_last_output_height != g_logged_output_height) {
        std::fprintf(stderr, "[saltynx] RES %ux%u (rendered), output %ux%u\n",
                     unsigned(g_last_width), unsigned(g_last_height),
                     unsigned(g_last_output_width), unsigned(g_last_output_height));
    }
#endif
    g_logged_width = g_last_width;
    g_logged_height = g_last_height;
    g_logged_output_width = g_last_output_width;
    g_logged_output_height = g_last_output_height;
}

bool ValidReverse(const BlockReverseNx* block) {
    return block != nullptr && block->magic == kMagicReverseNx;
}

// With the page already mapped, look for the blocks again. No IPC and no session.
bool Hook() {
    BlockFps* block = AdoptFps(static_cast<BlockFps*>(SearchMark(kMagicFps)));
    if (block) {
        g_fps.store(block, std::memory_order_release);
        SeedBlock(block);
    }
    BlockReverseNx* reverse = static_cast<BlockReverseNx*>(SearchMark(kMagicReverseNx));
    if (reverse) {
        g_reverse.store(reverse, std::memory_order_release);
    }
    return block != nullptr;
}

// If SaltyNX was injected into this process, its shared memory is already mapped here.
bool SearchSharedOwnMemory() {
    uint64_t address = 0;
    for (int regions = 0; regions < 4096; ++regions) {
        MemoryInfo info{};
        u32 pages = 0;
        if (R_FAILED(svcQueryMemory(&info, &pages, address))) {
            return false;
        }
        if (info.size == 0) {
            return false;
        }
        if (info.type == MemType_SharedMem && (info.perm & Perm_Rw) == Perm_Rw && info.size >= kSharedSize) {
            auto* base = reinterpret_cast<uint8_t*>(uintptr_t(info.addr));
            const size_t bytes = size_t(info.size) < 0x10000 ? size_t(info.size) : 0x10000;
            if (SearchMarkIn(base, bytes, kMagicFps) || SearchMarkIn(base, bytes, kMagicReverseNx)) {
                g_base = base;
                g_bytes = bytes;
                return true;
            }
        }
        const uint64_t next = info.addr + info.size;
        if (next <= address) {
            return false;
        }
        address = next;
    }
    return false;
}

void Diagnostic(Result rc_saltysd) {
    if (rc_saltysd == 0) {
        Warning("[saltynx] not even attempted: the process has no room for another port session");
    } else {
        WarningNum("[saltynx] cannot connect to the SaltyNX ports. Last error", rc_saltysd);
    }

    u64 title = 0;
    if (R_SUCCEEDED(svcGetInfo(&title, InfoType_ProgramId, CUR_PROCESS_HANDLE, 0))) {
        std::fprintf(stderr, "[saltynx] our TID: %016llX\n", (unsigned long long)title);
    }

    static const char* const kTwoPorts[2] = {"InjectServ", "SaltySD"};
    for (const char* p : kTwoPorts) {
        Handle h = INVALID_HANDLE;
        const Result rc = svcConnectToNamedPort(&h, p);
        if (R_SUCCEEDED(rc)) {
            svcCloseHandle(h);
            Warning(p[0] == 'I' ? "[saltynx] InjectServ port: connects OK" : "[saltynx] SaltySD port: connects OK");
        } else {
            WarningNum(p[0] == 'I' ? "[saltynx] InjectServ port: error" : "[saltynx] SaltySD port: error", rc);
        }
    }

    Handle control = INVALID_HANDLE;
    const Result rc_sm = svcConnectToNamedPort(&control, "sm:");
    if (R_SUCCEEDED(rc_sm)) {
        svcCloseHandle(control);
        Warning("[saltynx] control: 'sm:' DOES give a new session, so the limit is on the SaltyNX port");
    } else {
        WarningNum("[saltynx] control: 'sm:' does not give a session either, so the limit is OURS. Error", rc_sm);
    }

    u64 raw = 0;
    Result rc_lim = svcGetInfo(&raw, InfoType_ResourceLimit, INVALID_HANDLE, 0);
    if (R_FAILED(rc_lim)) {
        rc_lim = svcGetInfo(&raw, InfoType_ResourceLimit, CUR_PROCESS_HANDLE, 0);
    }
    if (R_FAILED(rc_lim)) {
        WarningNum("[saltynx] cannot read the process limits. Error", rc_lim);
        return;
    }
    const Handle limit = static_cast<Handle>(raw);
    struct Resource {
        const char* name;
        LimitableResource which;
    };
    const Resource kResources[] = {
        {"[saltynx] sessions used / cap:", LimitableResource_Sessions},
        {"[saltynx] events used / cap:", LimitableResource_Events},
        {"[saltynx] threads used / cap:", LimitableResource_Threads},
        {"[saltynx] transfer memories used / cap:", LimitableResource_TransferMemories},
    };
    for (const Resource& r : kResources) {
        s64 now = 0;
        s64 cap = 0;
        if (R_SUCCEEDED(svcGetResourceLimitCurrentValue(&now, limit, r.which)) &&
            R_SUCCEEDED(svcGetResourceLimitLimitValue(&cap, limit, r.which))) {
            WarningTwo(r.name, (long long)now, (long long)cap);
        }
    }
    svcCloseHandle(limit);
}

// --- Making room for a session ---
// Homebrew launched by title takeover or a forwarder may have 1 service session, already used by 'sm:'.
// First try raising our own session cap (SVC 0x7E, only if hinted). If that is not possible, release 'sm:'
// for a moment and open it again right after.

Handle OpenLimitOfResources() {
    u64 raw = 0;
    if (R_SUCCEEDED(svcGetInfo(&raw, InfoType_ResourceLimit, INVALID_HANDLE, 0))) {
        return static_cast<Handle>(raw);
    }
    if (R_SUCCEEDED(svcGetInfo(&raw, InfoType_ResourceLimit, CUR_PROCESS_HANDLE, 0))) {
        return static_cast<Handle>(raw);
    }
    return INVALID_HANDLE;
}

bool HasSiteForASession(Handle limit) {
    s64 now = 0;
    s64 cap = 0;
    if (R_FAILED(svcGetResourceLimitCurrentValue(&now, limit, LimitableResource_Sessions)) ||
        R_FAILED(svcGetResourceLimitLimitValue(&cap, limit, LimitableResource_Sessions))) {
        return true;
    }
    return now < cap;
}

bool MakeSite(bool* sm_closed, bool allow_drop_sm) {
    *sm_closed = false;
    const Handle limit = OpenLimitOfResources();
    if (limit == INVALID_HANDLE) {
        return true;
    }
    bool site = HasSiteForASession(limit);

    if (!site) {
        if (envIsSyscallHinted(0x7E)) {
            s64 cap = 0;
            svcGetResourceLimitLimitValue(&cap, limit, LimitableResource_Sessions);
            const Result rc = svcSetResourceLimitLimitValue(limit, LimitableResource_Sessions,
                                                            static_cast<u64>(cap + 4));
            if (R_SUCCEEDED(rc)) {
                site = HasSiteForASession(limit);
                WarningTwo("[saltynx] raised the process session cap:", (long long)cap, (long long)(cap + 4));
            } else {
                WarningNum("[saltynx] raising the session cap is not allowed. Error", rc);
            }
        } else {
#ifndef RS64_RELEASE
            Warning("[saltynx] the loader does not allow svcSetResourceLimitLimitValue (SVC 0x7E)");
#endif
        }
    }

    if (!site && allow_drop_sm) {
        g_sm_mutex.lock();
        smExit();
        if (HasSiteForASession(limit)) {
            *sm_closed = true;
            site = true;
#ifndef RS64_RELEASE
            Warning("[saltynx] released 'sm:' for a moment to make room");
#endif
        } else {
            smInitialize();
            g_sm_mutex.unlock();
#ifndef RS64_RELEASE
            Warning("[saltynx] even releasing 'sm:' there is no room for a session");
#endif
        }
    }

    svcCloseHandle(limit);
    return site;
}

struct ReturnSm {
    bool active = false;
    ~ReturnSm() {
        if (active) {
            smInitialize();
            g_sm_mutex.unlock();
        }
    }
};

}  // namespace

void Start() {
    if (g_tick_first_attempt == 0) {
        g_tick_first_attempt = armGetSystemTick();
    }
    if (g_start_tick == 0) {
        g_start_tick = armGetSystemTick();
    }

    BlockFps* previous_block = g_fps.load(std::memory_order_acquire);
    if (!ValidBlock(previous_block)) {
        g_fps.store(nullptr, std::memory_order_release);
        previous_block = nullptr;
    }
    BlockReverseNx* previous_reverse = g_reverse.load(std::memory_order_acquire);
    if (!ValidReverse(previous_reverse)) {
        if (previous_reverse) {
            g_reverse.store(nullptr, std::memory_order_release);
        }
        previous_reverse = nullptr;
    }
    if (previous_block && previous_reverse) {
        return;
    }

    if (g_mapped && Hook() && g_reverse.load(std::memory_order_acquire)) {
        return;
    }

    ReturnSm return_value;
    // Raising the cap is tried from the start. Releasing 'sm:' waits until the startup services of SDL and the
    // game are open, then is retried once a minute if it was not possible earlier.
    const bool drop_sm =
        g_attempts >= kDropSmAttempt && (g_attempts < 20 || (g_attempts % 60) == 0);
    const bool with_site = MakeSite(&return_value.active, drop_sm);
    const int laps = return_value.active ? 1 : (g_attempts == 0 ? 20 : 2);
    bool ready = false;

    static const char* const kPorts[2] = {"SaltySD", "InjectServ"};
    uint64_t displacement = 0;
    bool reserved = false;
    uint64_t reverse_displacement = 0;
    bool reverse_reserved = false;
    Result rc_port = 0;
    Result rc_handler = 0;
    const char* name = nullptr;

    for (int i = 0; i < laps && !ready && with_site; ++i) {
        for (const char* candidate : kPorts) {
            Handle port = INVALID_HANDLE;
            rc_port = svcConnectToNamedPort(&port, candidate);
            if (R_FAILED(rc_port)) {
                continue;
            }
            Service service{};
            service.session = port;

            bool have_page = g_mapped;
            if (!have_page) {
                Handle memory = INVALID_HANDLE;
                rc_handler = RequestHandler(&service, &memory);
                if (R_SUCCEEDED(rc_handler)) {
                    shmemLoadRemote(&g_memory, memory, kSharedSize, Perm_Rw);
                    if (R_SUCCEEDED(shmemMap(&g_memory))) {
                        g_base = static_cast<uint8_t*>(shmemGetAddr(&g_memory));
                        g_bytes = kSharedSize;
                        g_mapped = true;
                        have_page = true;
                    }
                }
            }
            if (have_page) {
                ready = true;
                name = candidate;
                if (!SearchMark(kMagicFps)) {
                    reserved = R_SUCCEEDED(ReserveMemory(&service, sizeof(BlockFps), &displacement)) &&
                               displacement + sizeof(BlockFps) <= g_bytes;
                }
                if (!SearchMark(kMagicReverseNx)) {
                    reverse_reserved =
                        R_SUCCEEDED(ReserveMemory(&service, sizeof(BlockReverseNx), &reverse_displacement)) &&
                        reverse_displacement + sizeof(BlockReverseNx) <= g_bytes;
                }
            }

            Finish(&service);
            svcCloseHandle(port);
            if (ready) {
                break;
            }
        }
        if (!ready) {
            svcSleepThread(10 * 1000 * 1000);
        }
    }

    if (return_value.active) {
        smInitialize();
        return_value.active = false;
        g_sm_mutex.unlock();
    }

    if (name && !g_warned_connection) {
        g_warned_connection = true;
#ifndef RS64_RELEASE
        Warning(name[0] == 'S' ? "[saltynx] connected through SaltySD" : "[saltynx] connected through InjectServ");
#endif
    }
    if (!g_mapped) {
        if (!g_warned_first_error && rc_port != 0) {
            g_warned_first_error = true;
            WarningNum("[saltynx] cannot connect yet. Error", rc_port);
        }
        if (R_FAILED(rc_handler) && !g_warned_no_memory) {
            g_warned_no_memory = true;
            WarningNum("[saltynx] some port connects but does not give the shared memory; error", rc_handler);
        }
        if (!SearchSharedOwnMemory()) {
            ++g_attempts;
#ifndef RS64_RELEASE
            if (g_attempts == 5 || g_attempts == 30) {
                Diagnostic(rc_port);
            } else if (g_attempts % 600 == 0) {
                WarningNum("[saltynx] still retrying without success. Error", rc_port);
            }
#else
            if (g_attempts % 600 == 0) {
                WarningNum("[saltynx] still retrying without success. Error", rc_port);
            }
#endif
            return;
        }
        g_mapped = true;
#ifndef RS64_RELEASE
        Warning("[saltynx] no session on the ports, but their shared memory was already mapped here");
#endif
    }

    BlockFps* existing = AdoptFps(static_cast<BlockFps*>(SearchMark(kMagicFps)));
    if (existing) {
        g_fps.store(existing, std::memory_order_release);
        if (!g_warned_block) {
            g_warned_block = true;
#ifndef RS64_RELEASE
            Warning("[saltynx] FPS block already present: writing over it");
#endif
        }
    } else if (reserved) {
        BlockFps* block = AdoptFps(reinterpret_cast<BlockFps*>(g_base + displacement));
        g_fps.store(block, std::memory_order_release);
#ifndef RS64_RELEASE
        WarningNum("[saltynx] FPS block created at offset", (long long)displacement);
#endif
    } else if (!g_warned_no_site) {
        g_warned_no_site = true;
#ifndef RS64_RELEASE
        Warning("[saltynx] no room for the FPS block; retrying once per second");
#endif
    }

    BlockReverseNx* existing_reverse = static_cast<BlockReverseNx*>(SearchMark(kMagicReverseNx));
    if (existing_reverse) {
        // Keep the mode saved by the overlay; only the pointer is adopted.
        g_reverse.store(existing_reverse, std::memory_order_release);
        if (!g_warned_reverse_block) {
            g_warned_reverse_block = true;
#ifndef RS64_RELEASE
            Warning("[saltynx] ReverseNX-RT block already present");
#endif
        }
    } else if (reverse_reserved) {
        auto* block = reinterpret_cast<BlockReverseNx*>(g_base + reverse_displacement);
        std::memset(block, 0, sizeof(*block));
        block->magic = kMagicReverseNx;
        block->def = true;  // controlled by the system until the player picks a mode in the overlay
        g_reverse.store(block, std::memory_order_release);
#ifndef RS64_RELEASE
        WarningNum("[saltynx] ReverseNX-RT block created at offset", (long long)reverse_displacement);
#endif
    } else if (!g_warned_reverse_no_site) {
        g_warned_reverse_no_site = true;
#ifndef RS64_RELEASE
        Warning("[saltynx] no room for the ReverseNX-RT block; retrying once per second");
#endif
    }

    BlockFps* block = g_fps.load(std::memory_order_acquire);
    if (block) {
        SeedBlock(block);
        g_attempts = 0;
    } else {
        ++g_attempts;
    }
}

void Heartbeat(uint32_t width, uint32_t height) {
    const uint64_t presented = g_presents.fetch_add(1, std::memory_order_relaxed) + 1;
    g_width.store(width, std::memory_order_relaxed);
    g_height.store(height, std::memory_order_relaxed);

    static const BlockFps* last_seen = nullptr;  // present thread only
    static uint64_t tick_previous = 0;
    static unsigned tick_pos = 0;
    BlockFps* block = g_fps.load(std::memory_order_acquire);
    if (!ValidBlock(block)) {
        if (block) {
            g_fps.compare_exchange_strong(block, nullptr, std::memory_order_release, std::memory_order_acquire);
        }
        // Reset the tick baseline so the next attached block does not get one huge interval.
        last_seen = nullptr;
        tick_previous = 0;
        tick_pos = 0;
        return;
    }
    block->plugin_active = true;
    block->api = kApiVulkan;

    if (last_seen != block) {
        last_seen = block;
        tick_previous = 0;
        tick_pos = 0;
    }

    const uint64_t now = armGetSystemTick();
    if (tick_previous != 0) {
        const uint64_t jump = now - tick_previous;
        const uint32_t ticks = uint32_t(jump > 0xFFFFFFFFull ? 0xFFFFFFFFull : (jump ? jump : 1));
        block->ticks[tick_pos] = ticks;
        FillEmptyTicks(block, ticks);
        tick_pos = (tick_pos + 1) % 10;
    }
    tick_previous = now;
    block->frame_number = presented;

    const uint32_t render_width = g_render_width.load(std::memory_order_relaxed);
    const uint32_t render_height = g_render_height.load(std::memory_order_relaxed);
    const uint32_t res_width = (render_width && render_height) ? render_width : width;
    const uint32_t res_height = (render_width && render_height) ? render_height : height;
    if (res_width && res_height) {
        const uint16_t how_many = block->fps ? block->fps : uint16_t(1);
        const ResolutionCalls r = {uint16_t(res_width), uint16_t(res_height), how_many};
        block->render[0] = r;
        block->viewport[0] = r;
    }
}

void Rendered(uint32_t width, uint32_t height) {
    if (width && height) {
        g_render_width.store(width, std::memory_order_relaxed);
        g_render_height.store(height, std::memory_order_relaxed);
    }
}

bool IsDocked(bool real_docked) {
    BlockReverseNx* block = g_reverse.load(std::memory_order_acquire);
    if (!ValidReverse(block)) {
        if (block) {
            g_reverse.compare_exchange_strong(block, nullptr, std::memory_order_release, std::memory_order_acquire);
        }
        return real_docked;
    }
    return block->def ? real_docked : block->is_docked;
}

void Tick() {
    // Output size follows the effective mode: 1280x720 handheld, 1920x1080 docked. The swapchain resizes live.
    const bool real_docked = appletGetOperationMode() == AppletOperationMode_Console;
    const bool docked = IsDocked(real_docked);
    BlockReverseNx* reverse_block = g_reverse.load(std::memory_order_acquire);
    bool reverse_controls = false;
    if (ValidReverse(reverse_block)) {
        reverse_block->plugin_active = true;
        if (reverse_block->def) {
            reverse_block->is_docked = real_docked;
        } else {
            reverse_controls = true;
        }
    }
    const uint32_t out_width = docked ? 1920u : 1280u;
    const uint32_t out_height = docked ? 1080u : 720u;
    CvnxSetSwapChainSize(out_width, out_height);
    if (!g_logged_mode_set || g_logged_docked != docked || g_logged_reverse_controls != reverse_controls) {
        std::fprintf(stderr, "[saltynx] mode: %s (%s), output %ux%u\n",
                     docked ? "docked" : "handheld", reverse_controls ? "ReverseNX-RT" : "system",
                     unsigned(out_width), unsigned(out_height));
        g_logged_mode_set = true;
        g_logged_docked = docked;
        g_logged_reverse_controls = reverse_controls;
    }

    const uint64_t now = armGetSystemTick();
    const uint64_t freq = armGetSystemTickFreq();
    const uint64_t presents = g_presents.load(std::memory_order_acquire);
    const uint32_t output_width = g_width.load(std::memory_order_relaxed);
    const uint32_t output_height = g_height.load(std::memory_order_relaxed);
    const uint32_t render_width = g_render_width.load(std::memory_order_relaxed);
    const uint32_t render_height = g_render_height.load(std::memory_order_relaxed);
    const uint32_t width = (render_width && render_height) ? render_width : output_width;
    const uint32_t height = (render_width && render_height) ? render_height : output_height;

    double fps = 0.0;
    const uint64_t base_tick = g_tick_last_update ? g_tick_last_update : g_start_tick;
    if (base_tick != 0 && freq != 0 && now > base_tick && presents >= g_presents_last_update) {
        fps = double(presents - g_presents_last_update) * double(freq) / double(now - base_tick);
    }
    g_tick_last_update = now;
    g_presents_last_update = presents;
    if (!(fps >= 0.0)) {
        fps = 0.0;
    }
    if (fps > 255.0) {
        fps = 255.0;
    }

    g_fps_history[g_fps_pos] = fps;
    g_fps_pos = (g_fps_pos + 1) % kFpsHistory;
    if (g_fps_count < kFpsHistory) {
        ++g_fps_count;
    }
    double sum = 0.0;
    for (unsigned i = 0; i < g_fps_count; ++i) {
        sum += g_fps_history[i];
    }
    const double average = g_fps_count ? sum / double(g_fps_count) : 0.0;

    g_last_fps = uint8_t(fps + 0.5);
    g_last_average = float(average);
    if (width && height) {
        g_last_width = uint16_t(width);
        g_last_height = uint16_t(height);
    }
    if (output_width && output_height) {
        g_last_output_width = uint16_t(output_width);
        g_last_output_height = uint16_t(output_height);
    }
    g_last_frames = presents;

    BlockFps* block = g_fps.load(std::memory_order_acquire);
    if (!ValidBlock(block)) {
        if (block) {
            g_fps.compare_exchange_strong(block, nullptr, std::memory_order_release, std::memory_order_acquire);
        }
        Start();
        block = g_fps.load(std::memory_order_acquire);
    }
    if (block) {
        SeedBlock(block);
        LogSizes(block);
    }
}

Status GetStatus() {
    Status s;
    BlockFps* fps = g_fps.load(std::memory_order_acquire);
    BlockReverseNx* rev = g_reverse.load(std::memory_order_acquire);
    s.fps_block = ValidBlock(fps);
    s.reverse_block = ValidReverse(rev);
    s.reverse_controls = s.reverse_block && !rev->def;
    s.connected = s.fps_block || s.reverse_block;
    s.render_width = g_render_width.load(std::memory_order_relaxed);
    s.render_height = g_render_height.load(std::memory_order_relaxed);
    s.output_width = g_width.load(std::memory_order_relaxed);
    s.output_height = g_height.load(std::memory_order_relaxed);
    return s;
}

}  // namespace switch_saltynx

extern "C" void cvnx_sm_lock() { switch_saltynx::g_sm_mutex.lock(); }
extern "C" void cvnx_sm_unlock() { switch_saltynx::g_sm_mutex.unlock(); }

extern "C" void CvnxSaltyNxPresent(uint32_t width, uint32_t height) {
    switch_saltynx::Heartbeat(width, height);
}

extern "C" void CvnxSaltyNxRendered(uint32_t width, uint32_t height) {
    switch_saltynx::Rendered(width, height);
}
