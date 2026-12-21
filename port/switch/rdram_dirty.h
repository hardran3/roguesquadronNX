// Dirty-page map of the 8 MB game RAM (Switch, structural speed plan stage A).
//
// Every write to game RAM marks its 4 KB page. The snapshot code moves the map into
// each graphics task (copy + clear): RT64's framebuffer RAM check uses it to hash only
// the framebuffers that were written, and the snapshot copies only the written pages
// into the triple-buffered parse copy. ROGUESQ_RDRAM_DIRTY=1 turns it on (default off
// until verified on hardware).
//
// The game thread marks pages from the recompiled store macros (MEM_*_STORE in
// recomp.h) with a plain byte store; only the snapshot (same thread) clears the map.
// Writers on other threads (RSP DMA) and whole-range writers (PI DMA, save reads, host
// code) call the range helper, which shares the snapshot's lock.
#pragma once
#include <stdint.h>

#define RS64_RDRAM_DIRTY_PAGES 2048
#define RS64_RDRAM_DIRTY_PAGE_SHIFT 12
#define RS64_RDRAM_DIRTY_PAGE_SIZE 4096u
#define RS64_RDRAM_DIRTY_SIZE 0x800000u
#define RS64_RDRAM_DIRTY_WORDS (RS64_RDRAM_DIRTY_PAGES / 64)

#ifdef __cplusplus
extern "C" {
#endif

extern uint8_t g_rs64_rdram_dirty_pages[RS64_RDRAM_DIRTY_PAGES];
extern volatile uint32_t g_rs64_rdram_mark;   // nonzero: writes mark their page

// Reads ROGUESQ_RDRAM_DIRTY and fills the map with all pages dirty (first task).
void rs64_rdram_dirty_init(void);
int rs64_rdram_dirty_active(void);
void rs64_rdram_dirty_enable(int on);

// Bitmap of the pages written since the last call, then clear the map. Game thread.
void rs64_rdram_dirty_take(uint64_t out[RS64_RDRAM_DIRTY_WORDS]);

// Marks every page touched by [guest_addr, guest_addr + len).
void rs64_rdram_dirty_mark_range(uint32_t guest_addr, uint32_t len);

// ORs the pages written since the last take into out, without clearing the map.
// Other threads can write between a take and a check; these pages are in the next
// snapshot's map too, so a check can include them without losing them.
void rs64_rdram_dirty_live_or(uint64_t out[RS64_RDRAM_DIRTY_WORDS]);

#ifdef __cplusplus
}
#endif

// Fast inline mark for a store to game RAM. The page index wraps (no branch): an
// address above 8 MB (the patch area) only marks an unrelated game page dirty, which
// costs one extra framebuffer hash or page copy and never corrupts memory.
#ifdef __SWITCH__
static inline void rs64_rdram_mark(uint32_t guest_addr) {
    if (g_rs64_rdram_mark) {
        const uint32_t page = (guest_addr - 0x80000000u) >> RS64_RDRAM_DIRTY_PAGE_SHIFT;
        g_rs64_rdram_dirty_pages[page & (RS64_RDRAM_DIRTY_PAGES - 1)] = 1;
    }
}
#define RS64_RDRAM_MARK(addr) rs64_rdram_mark(addr)
#define RS64_RDRAM_MARK_RANGE(guest_addr, len) rs64_rdram_dirty_mark_range((guest_addr), (len))
#endif
