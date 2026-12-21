// PGO profile stream writer for the Switch instrumented build.
// Modeled on Renut's app/src/banjo_pgo.cpp: libgcov does not write usable files on the console
// filesystem, so a libnx thread converts the gcov_info section to streams on SD.
#include "pgo_switch.h"

#if defined(RS64_PGO_GENERATE)

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <switch.h>

extern "C" {
#include <gcov.h>
}

extern "C" const struct gcov_info* const __start_gcov_info[];
extern "C" const struct gcov_info* const __stop_gcov_info[];

namespace rs64::pgo {
namespace {

constexpr u64 kDumpPeriodNs = 60ULL * 1000 * 1000 * 1000;  // 60 s; 2-3 minute runs get a dump at 60/120/180 s
constexpr u64 kSleepSliceNs = 100ULL * 1000 * 1000;       // lets stop() join quickly
constexpr int kSleepSlices = static_cast<int>(kDumpPeriodNs / kSleepSliceNs);
constexpr const char* kProfileDir = "sdmc:/switch/rs64recomp/pgo";

struct Sink {
    FILE* file = nullptr;
    std::vector<std::unique_ptr<unsigned char[]>> allocations;
};

void write_callback(const void* data, unsigned length, void* arg) {
    Sink* sink = static_cast<Sink*>(arg);
    if (sink->file != nullptr && length > 0) {
        fwrite(data, 1, length, sink->file);
    }
}

void filename_callback(const char* name, void* arg) {
    if (name != nullptr) {
        __gcov_filename_to_gcfn(name, write_callback, arg);
    }
}

void* allocate_callback(unsigned length, void* arg) {
    Sink* sink = static_cast<Sink*>(arg);
    auto buffer = std::make_unique<unsigned char[]>(length);
    void* pointer = buffer.get();
    sink->allocations.push_back(std::move(buffer));
    return pointer;
}

std::mutex g_dump_mutex;
std::atomic<bool> g_stopping{false};
std::atomic<bool> g_started{false};
Thread g_thread{};

std::filesystem::path next_stream_path() {
    std::filesystem::path folder = kProfileDir;
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    for (unsigned index = 1; index < 10000; ++index) {
        const auto candidate = folder / ("rs64_pgo_" + std::to_string(index) + ".stream");
        const auto temp = folder / ("rs64_pgo_" + std::to_string(index) + ".tmp");
        if (!std::filesystem::exists(candidate, ec) && !std::filesystem::exists(temp, ec)) {
            return candidate;
        }
    }
    return {};
}

void dump_now() {
    std::lock_guard<std::mutex> lock(g_dump_mutex);
    const std::filesystem::path path = next_stream_path();
    if (path.empty()) {
        fprintf(stderr, "[PGO] no free stream filename\n");
        return;
    }
    std::filesystem::path temp = path;
    temp.replace_extension(".tmp");

    Sink sink;
    sink.file = fopen(temp.string().c_str(), "wb");
    if (sink.file == nullptr) {
        fprintf(stderr, "[PGO] cannot open %s\n", temp.string().c_str());
        return;
    }
    static char file_buffer[1 << 20];
    setvbuf(sink.file, file_buffer, _IOFBF, sizeof(file_buffer));

    for (const struct gcov_info* const* info = __start_gcov_info; info < __stop_gcov_info; ++info) {
        __gcov_info_to_gcda(*info, filename_callback, write_callback, allocate_callback, &sink);
    }
    const bool write_ok = fflush(sink.file) == 0 && !ferror(sink.file);
    fclose(sink.file);

    std::error_code ec;
    if (!write_ok) {
        fprintf(stderr, "[PGO] write failed for %s\n", temp.string().c_str());
        std::filesystem::remove(temp, ec);
        return;
    }
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        fprintf(stderr, "[PGO] rename failed for %s: %s\n", path.string().c_str(), ec.message().c_str());
        std::filesystem::remove(temp, ec);
        return;
    }
    fprintf(stderr, "[PGO] saved %s\n", path.string().c_str());
}

void dump_loop(void*) {
    for (;;) {
        for (int slice = 0; slice < kSleepSlices && !g_stopping.load(); ++slice) {
            svcSleepThread(kSleepSliceNs);
        }
        if (g_stopping.load()) {
            break;
        }
        dump_now();
    }
}

}  // namespace

void start() {
    if (g_started.exchange(true)) {
        return;
    }
    g_stopping.store(false);
    // Create the folder now so the first dump has it ready.
    std::error_code ec;
    std::filesystem::create_directories(kProfileDir, ec);
    if (R_FAILED(threadCreate(&g_thread, dump_loop, nullptr, nullptr, 0x10000, 0x3B, -2)) ||
        R_FAILED(threadStart(&g_thread))) {
        fprintf(stderr, "[PGO] failed to start dump thread\n");
        g_started.store(false);
        return;
    }
    fprintf(stderr, "[PGO] dumping profiles to %s every 60 s\n", kProfileDir);
}

void stop() {
    if (!g_started.exchange(false)) {
        return;
    }
    g_stopping.store(true);
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
    dump_now();
}

}  // namespace rs64::pgo

#else

namespace rs64::pgo {
void start() {}
void stop() {}
}  // namespace rs64::pgo

#endif
