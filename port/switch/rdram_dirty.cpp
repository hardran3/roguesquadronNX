// Dirty-page map of the 8 MB game RAM (Switch). See rdram_dirty.h.
#include "rdram_dirty.h"

#include <cstdlib>
#include <cstring>
#include <mutex>

extern "C" {
uint8_t g_rs64_rdram_dirty_pages[RS64_RDRAM_DIRTY_PAGES];
volatile uint32_t g_rs64_rdram_mark = 0;
}

namespace {
// Serializes whole-range marks from other threads (RSP DMA) with the game thread's
// take/clear. Per-store marks on the game thread never race with take (same thread);
// other threads do not use the store macros on live RDRAM.
std::mutex g_range_mutex;
}

extern "C" void rs64_rdram_dirty_init(void) {
    // Default on; ROGUESQ_RDRAM_DIRTY=0 turns it off for a test run.
    const char* e = std::getenv("ROGUESQ_RDRAM_DIRTY");
    const bool on = (e == nullptr) || (*e != '\0' && *e != '0');
    g_rs64_rdram_mark = on ? 1u : 0u;
    std::memset(g_rs64_rdram_dirty_pages, on ? 1 : 0, sizeof(g_rs64_rdram_dirty_pages));
}

extern "C" int rs64_rdram_dirty_active(void) {
    return g_rs64_rdram_mark != 0u;
}

extern "C" void rs64_rdram_dirty_enable(int on) {
    g_rs64_rdram_mark = on ? 1u : 0u;
}

extern "C" void rs64_rdram_dirty_take(uint64_t out[RS64_RDRAM_DIRTY_WORDS]) {
    std::lock_guard<std::mutex> lock(g_range_mutex);
    std::memset(out, 0, sizeof(uint64_t) * RS64_RDRAM_DIRTY_WORDS);
    for (uint32_t p = 0; p < RS64_RDRAM_DIRTY_PAGES; ++p) {
        if (g_rs64_rdram_dirty_pages[p]) {
            out[p >> 6] |= 1ull << (p & 63);
        }
    }
    std::memset(g_rs64_rdram_dirty_pages, 0, sizeof(g_rs64_rdram_dirty_pages));
}

extern "C" void rs64_rdram_dirty_live_or(uint64_t out[RS64_RDRAM_DIRTY_WORDS]) {
    std::lock_guard<std::mutex> lock(g_range_mutex);
    for (uint32_t p = 0; p < RS64_RDRAM_DIRTY_PAGES; ++p) {
        if (g_rs64_rdram_dirty_pages[p]) {
            out[p >> 6] |= 1ull << (p & 63);
        }
    }
}

extern "C" void rs64_rdram_dirty_mark_range(uint32_t guest_addr, uint32_t len) {
    if (!g_rs64_rdram_mark || len == 0) {
        return;
    }
    const uint32_t lo = guest_addr - 0x80000000u;
    if (lo >= RS64_RDRAM_DIRTY_SIZE) {
        return;
    }
    uint32_t hi = lo + len;
    if ((hi < lo) || (hi > RS64_RDRAM_DIRTY_SIZE)) {
        hi = RS64_RDRAM_DIRTY_SIZE;
    }
    std::lock_guard<std::mutex> lock(g_range_mutex);
    for (uint32_t p = lo >> RS64_RDRAM_DIRTY_PAGE_SHIFT; p <= ((hi - 1) >> RS64_RDRAM_DIRTY_PAGE_SHIFT); ++p) {
        g_rs64_rdram_dirty_pages[p] = 1;
    }
}
