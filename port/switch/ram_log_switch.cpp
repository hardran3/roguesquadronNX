// Diagnostic app-log capture for Switch.
//
// SD-card writes are slow, so a heavy diagnostic run must not touch the card for every
// buffered line. With RS64_RAM_LOG, linker --wrap=_write_r sends writes to fd 1 and fd 2
// into RAM vectors. The heartbeat calls maybe_dump() once a second and writes the new
// bytes to the card, so a crash keeps the log up to about one second before the freeze.
// finish() appends the remaining tail on normal exit (or an early exit).
#include "ram_log_switch.h"

#ifdef RS64_RAM_LOG

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <vector>

#include <sys/reent.h>
#include <unistd.h>

extern "C" {
    ssize_t __real__write_r(struct _reent *ptr, int fd, const void *buf, size_t cnt);
}

namespace {
    struct Stream {
        std::vector<uint8_t> data;
        size_t sent = 0;
    };

    // fd 1 -> stdout log (rs64recomp.log), fd 2 -> stderr log (rs64recomp.err.log).
    Stream g_streams[2];
    std::mutex g_capture_mutex;
    std::mutex g_dump_mutex;
    std::atomic<bool> g_active{false};
    bool g_dumped = false;
    std::chrono::steady_clock::time_point g_start;

    void append_capture(int fd, const void *buf, size_t len) {
        if (len == 0) return;
        std::lock_guard<std::mutex> lock(g_capture_mutex);
        Stream &s = g_streams[fd - 1];
        const auto *p = static_cast<const uint8_t *>(buf);
        s.data.insert(s.data.end(), p, p + len);
    }

    // Write captured bytes through the real newlib writer, which owns the SD file handle
    // set up by freopen(). Never call write() here: it is wrapped to this same path.
    size_t write_real(int fd, const uint8_t *data, size_t len) {
        size_t done = 0;
        struct _reent *reent = __getreent();
        while (done < len) {
            size_t chunk = len - done;
            if (chunk > 65536) chunk = 65536;
            const ssize_t n = __real__write_r(reent, fd, data + done, chunk);
            if (n <= 0) break;
            done += static_cast<size_t>(n);
        }
        return done;
    }

    // Push stdio buffers into the RAM vectors first, then append only the not-yet-written
    // bytes of each stream to its file. The capture lock is never held during card I/O.
    void dump_new() {
        std::fflush(stdout);
        std::fflush(stderr);
        std::lock_guard<std::mutex> dump_lock(g_dump_mutex);
        for (int fd = 1; fd <= 2; ++fd) {
            std::vector<uint8_t> chunk;
            {
                std::lock_guard<std::mutex> lock(g_capture_mutex);
                Stream &s = g_streams[fd - 1];
                if (s.sent >= s.data.size()) continue;
                chunk.assign(s.data.begin() + static_cast<std::ptrdiff_t>(s.sent), s.data.end());
            }
            if (chunk.empty()) continue;
            const size_t written = write_real(fd, chunk.data(), chunk.size());
            if (written > 0) {
                std::lock_guard<std::mutex> lock(g_capture_mutex);
                g_streams[fd - 1].sent += written;
            }
        }
    }
}

namespace rs64::ramlog {
    void begin() {
        std::lock_guard<std::mutex> lock(g_capture_mutex);
        g_streams[0] = Stream{};
        g_streams[1] = Stream{};
        g_streams[0].data.reserve(1 << 20);
        g_streams[1].data.reserve(4 << 20);
        g_dumped = false;
        g_start = std::chrono::steady_clock::now();
        g_active.store(true, std::memory_order_release);
    }

    void maybe_dump() {
        if (!g_active.load(std::memory_order_acquire)) return;
        dump_new();
        const auto elapsed = std::chrono::steady_clock::now() - g_start;
        if (!g_dumped && (elapsed >= std::chrono::seconds(120))) {
            g_dumped = true;
            // Keep a marker in the log. The next heartbeat flush sends it to RAM; finish() appends it.
            std::fputs("[CVNX] RAM log past 120 s, still written every second\n", stderr);
            std::fflush(stderr);
        }
    }

    void finish() {
        if (!g_active.load(std::memory_order_acquire)) return;
        dump_new();
        g_active.store(false, std::memory_order_release);
    }
}

extern "C" ssize_t __wrap__write_r(struct _reent *ptr, int fd, const void *buf, size_t cnt) {
    if ((fd == 1 || fd == 2) && g_active.load(std::memory_order_acquire)) {
        append_capture(fd, buf, cnt);
        return static_cast<ssize_t>(cnt);
    }
    return __real__write_r(ptr, fd, buf, cnt);
}

#endif
