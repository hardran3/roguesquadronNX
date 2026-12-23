// Switch LSFG 2x frame generation (port/switch/lsfg_switch.cpp).
// Uses Vista's lsfg-deko3d: Lossless.dll is converted to a shader cache on the Switch in a
// background thread, then the generator makes one intermediate frame from the real frames.
//
// One owner of the swapchain: a display thread. RT64 never acquires or presents a swapchain
// image while LSFG is on. RT64 draws each real frame into an offscreen texture and hands the
// pointer over in the present hook (one short queue push, no waits). The display thread does
// everything else: flow pass, generated draw, acquire, copy and present. Only it waits on the
// display refresh. Menus and the warmup show the real frame only.
#include "hle/rt64_rs64_host.h"
#include "game/game_state.h"
#include "video/video_config.h"

#include <deko3d.hpp>
#include <plume_deko3d.h>
#include <LSFGFrameGenerator.h>
#include <LSFGShaders.h>

#include <switch.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

// NX-FPS shared block (port/switch/switch_saltynx.cpp): called once per real frame only.
extern "C" void CvnxSaltyNxPresent(uint32_t width, uint32_t height);

namespace {

// Log one LSFG line and flush it now.
std::mutex g_logMutex;
void logLine(const char* format, ...) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    va_list args;
    va_start(args, format);
    std::fprintf(stderr, "[lsfg] ");
    std::vfprintf(stderr, format, args);
    std::fprintf(stderr, "\n");
    va_end(args);
    std::fflush(stderr);
}

constexpr const char* kDllShared = "sdmc:/config/lsfg/Lossless.dll";
constexpr const char* kDllOwn = "sdmc:/switch/rs64recomp/lsfg/Lossless.dll";
constexpr const char* kCacheBase = "sdmc:/switch/rs64recomp/lsfg/Cache/Deko3D";
constexpr uint32_t kMaxGenHeight = 720;
constexpr size_t kPrepareStackSize = 8 * 1024 * 1024;  // uam needs a deep stack (same as plume's compile thread)
constexpr uint32_t kCmdBlockSize = 256 * 1024;
constexpr uint32_t kScratchPerWarp = 64 * 1024;  // plume's queue

struct ShaderSlot {
    bool ready = false;
    bool failed = false;
    std::string directory;
};

struct GenKey {
    int quality = -1;  // 0 Quality, 1 Performance
    unsigned flow = 0;
    uint32_t width = 0;
    uint32_t height = 0;

    bool operator==(const GenKey& o) const {
        return quality == o.quality && flow == o.flow && width == o.width && height == o.height;
    }
};

// Shader preparation state. The RT64 present thread starts and polls the prepare thread;
// the display thread only reads the ready flag after a task carries generate=true.
std::atomic<bool> g_prepCancel{false};
std::atomic<bool> g_prepFinished{false};
bool g_prepThreadRunning = false;
pthread_t g_prepThread{};
bool g_prepPerformance = true;
Deko3DLSFG::PreparedShaders g_prepResult;
ShaderSlot g_slots[2];  // 0 Quality, 1 Performance
bool g_dllMissingLogged = false;

// Display thread state.
plume::Deko3DDevice* g_dev = nullptr;
std::unique_ptr<Deko3DLSFG::FrameGenerator> g_gen;
GenKey g_genKey;
GenKey g_failKey;
bool g_genFailed = false;
bool g_wasPaused = false;

// Our own command buffer for the blits and the generator chain. The display thread waits for
// the fence of an earlier list only before it reuses the buffer; the game path never does.
struct CmdState {
    DkMemBlock first = nullptr;
    DkCmdBuf cmd = nullptr;
    DkFence fence{};
    std::vector<DkMemBlock> extra;
    bool ready = false;
    bool pending = false;
} g_cmd;

// Charge the thread to the real frame handed over by the RT64 present thread. The hook only
// appends here and returns.
struct Task {
    void* renderDevice;
    void* swapChain;
    void* realTexture;
    int slot;
    bool generate;     // LSFG on, not paused, shaders ready
    bool performance;  // quality setting for this task
    unsigned flow;
    bool paused;
};
std::mutex g_taskMutex;
std::condition_variable g_taskCond;
std::vector<Task> g_tasks;
bool g_stop = false;
bool g_threadStarted = false;
std::thread g_displayThread;
std::atomic<int> g_pending{0};
std::atomic<bool> g_displayIdle{true};

void addMemoryCallback(void* user, DkCmdBuf, size_t minimum) {
    CmdState* c = static_cast<CmdState*>(user);
    const uint32_t size = std::max<uint32_t>(uint32_t(minimum), 128 * 1024);
    DkMemBlock block = g_dev ? g_dev->makeBlock(size, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached, "LSFG commands") : nullptr;
    if (block) {
        c->extra.push_back(block);
        dkCmdBufAddMemory(c->cmd, block, 0, size);
    }
}

bool ensureCmd() {
    if (g_cmd.ready) return true;
    if (!g_dev) return false;
    g_cmd.first = g_dev->makeBlock(kCmdBlockSize, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached, "LSFG commands");
    if (!g_cmd.first) return false;
    DkCmdBufMaker maker;
    dkCmdBufMakerDefaults(&maker, g_dev->dk);
    maker.userData = &g_cmd;
    maker.cbAddMem = addMemoryCallback;
    g_cmd.cmd = dkCmdBufCreate(&maker);
    if (!g_cmd.cmd) {
        g_dev->destroyBlock(g_cmd.first);
        g_cmd.first = nullptr;
        return false;
    }
    g_cmd.ready = true;
    g_cmd.pending = false;
    return true;
}

void destroyCmd() {
    if (g_dev) {
        std::lock_guard<std::mutex> lock(g_dev->queueMutex);
        if (g_dev->queue && !dkQueueIsInErrorState(g_dev->queue)) dkQueueWaitIdle(g_dev->queue);
    }
    if (g_cmd.cmd) dkCmdBufDestroy(g_cmd.cmd);
    g_cmd.cmd = nullptr;
    if (g_dev) {
        if (g_cmd.first) g_dev->destroyBlock(g_cmd.first);
        for (DkMemBlock block : g_cmd.extra) g_dev->destroyBlock(block);
    }
    g_cmd.first = nullptr;
    g_cmd.extra.clear();
    g_cmd.ready = false;
    g_cmd.pending = false;
}

// Start a command list. Waits for the previous list only on the display thread, before reusing
// the same command buffer; the GPU has usually finished it long before.
bool beginList() {
    if (!g_dev || !g_cmd.cmd) return false;
    if (g_cmd.pending) {
        dkFenceWait(&g_cmd.fence, 100'000'000LL);
        g_cmd.pending = false;
    }
    dkCmdBufClear(g_cmd.cmd);
    dkCmdBufAddMemory(g_cmd.cmd, g_cmd.first, 0, kCmdBlockSize);
    return true;
}

// Submit without a CPU wait: the shared queue keeps the order of the work.
bool submitList() {
    if (!g_dev || !g_cmd.cmd) return false;
    const DkCmdList list = dkCmdBufFinishList(g_cmd.cmd);
    std::lock_guard<std::mutex> lock(g_dev->queueMutex);
    if (!g_dev->queue || dkQueueIsInErrorState(g_dev->queue)) {
        logLine("queue is in error state");
        return false;
    }
    dkQueueSubmitCommands(g_dev->queue, list);
    dkQueueSignalFence(g_dev->queue, &g_cmd.fence, true);
    g_dev->noteSubmission();
    dkQueueFlush(g_dev->queue);
    g_cmd.pending = true;
    return true;
}

void blit(DkCmdBuf cmd, const DkImage& src, uint32_t sw, uint32_t sh, const DkImage& dst, uint32_t dw, uint32_t dh) {
    DkImageView sv, dv;
    dkImageViewDefaults(&sv, &src);
    dkImageViewDefaults(&dv, &dst);
    const DkImageRect sr{0, 0, 0, sw, sh, 1};
    const DkImageRect dr{0, 0, 0, dw, dh, 1};
    const uint32_t flags = (sw == dw && sh == dh) ? 0u : uint32_t(DkBlitFlag_FilterLinear);
    dkCmdBufBlitImage(cmd, &sv, &sr, &dv, &dr, flags, 0);
}

void generatorSize(uint32_t dispW, uint32_t dispH, uint32_t& genW, uint32_t& genH) {
    if (dispH <= kMaxGenHeight) {
        genW = dispW;
        genH = dispH;
        return;
    }
    // The generator works at 720 lines or fewer; the present path scales to the display.
    genH = kMaxGenHeight;
    genW = uint32_t((uint64_t(dispW) * kMaxGenHeight + dispH / 2) / dispH);
    genW &= ~1u;
    if (genW < 2) genW = 2;
}

const char* findDll() {
    for (const char* path : { kDllShared, kDllOwn }) {
        std::FILE* file = std::fopen(path, "rb");
        if (file) {
            std::fclose(file);
            return path;
        }
    }
    return nullptr;
}

void* prepareWorker(void*) {
    const bool performance = g_prepPerformance;
    const char* dll = findDll();
    const std::string cacheRoot = std::string(kCacheBase) + (performance ? "/Performance" : "/Quality");
    Deko3DLSFG::PreparedShaders result;
    if (dll) {
        result = Deko3DLSFG::PrepareShaders(performance, false, g_prepCancel, dll, cacheRoot);
    } else {
        result.error = "Lossless.dll not found";
    }
    g_prepResult = std::move(result);
    g_prepFinished.store(true, std::memory_order_release);
    return nullptr;
}

void startPrepare(bool performance) {
    const int slot = performance ? 1 : 0;
    const char* dll = findDll();
    if (!dll) {
        if (!g_dllMissingLogged) {
            logLine("Lossless.dll not found at %s or %s", kDllShared, kDllOwn);
            g_dllMissingLogged = true;
        }
        g_slots[slot].failed = true;
        return;
    }
    g_prepPerformance = performance;
    g_prepCancel.store(false, std::memory_order_relaxed);
    g_prepFinished.store(false, std::memory_order_relaxed);
    g_prepResult = {};
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, kPrepareStackSize);
    const int error = pthread_create(&g_prepThread, &attr, prepareWorker, nullptr);
    pthread_attr_destroy(&attr);
    if (error != 0) {
        logLine("could not start the prepare thread (%d)", error);
        g_slots[slot].failed = true;
        return;
    }
    g_prepThreadRunning = true;
    logLine("preparing %s shaders from %s", performance ? "Performance" : "Quality", dll);
}

void pollPrepare() {
    if (!g_prepThreadRunning || !g_prepFinished.load(std::memory_order_acquire)) return;
    pthread_join(g_prepThread, nullptr);
    g_prepThreadRunning = false;
    Deko3DLSFG::PreparedShaders result = std::move(g_prepResult);
    const int slot = g_prepPerformance ? 1 : 0;
    if (result.cancelled) return;
    if (!result.error.empty()) {
        logLine("%s shaders failed: %s", g_prepPerformance ? "Performance" : "Quality", result.error.c_str());
        g_slots[slot].failed = true;
        return;
    }
    g_slots[slot].ready = true;
    g_slots[slot].directory = std::move(result.directory);
    logLine("%s shaders ready (%s, cache %s, %u ms)", g_prepPerformance ? "Performance" : "Quality",
            result.usedFp16 ? "fp16" : "fp32", result.cacheHit ? "HIT" : "MISS", unsigned(result.readHashMs + result.prepareMs));
}

// RT64 present thread only: start or poll the shader preparation.
void updatePrepare(bool performance) {
    pollPrepare();
    if (g_prepThreadRunning) {
        if (g_prepPerformance != performance) g_prepCancel.store(true, std::memory_order_relaxed);
        return;
    }
    const int slot = performance ? 1 : 0;
    if (g_slots[slot].ready || g_slots[slot].failed) return;
    startPrepare(performance);
}

void destroyGenerator() {
    if (!g_gen) return;
    if (g_dev) {
        // Free the generator's blocks only once the queue has finished every command.
        std::lock_guard<std::mutex> lock(g_dev->queueMutex);
        if (g_dev->queue && !dkQueueIsInErrorState(g_dev->queue)) dkQueueWaitIdle(g_dev->queue);
    }
    g_gen.reset();
    g_genKey = {};
}

bool ensureGenerator(bool performance, unsigned flow, uint32_t dispW, uint32_t dispH) {
    uint32_t genW = 0, genH = 0;
    generatorSize(dispW, dispH, genW, genH);
    GenKey key{ performance ? 1 : 0, flow, genW, genH };
    if (g_gen && g_genKey == key) return !g_gen->Failed();
    if (g_gen && !(g_genKey == key)) destroyGenerator();
    if (g_genFailed && g_failKey == key) return false;
    g_genFailed = false;
    const int slot = performance ? 1 : 0;
    if (!g_slots[slot].ready) return false;

    Deko3DLSFG::Services services;
    services.device = g_dev->dk;
    services.scratchPerWarp = kScratchPerWarp;
    services.allocate = [](uint32_t size, uint32_t flags, const char* what) -> dk::UniqueMemBlock {
        DkMemBlock raw = g_dev ? g_dev->makeBlock(size, flags, what) : nullptr;
        if (!raw) return dk::UniqueMemBlock{};
        return dk::UniqueMemBlock(dk::MemBlock(raw));
    };
    services.retire = [](dk::UniqueMemBlock block) {
        if (!block || !g_dev) return;
        // Release the unique wrapper's handle without destroying it, then free it through the
        // device (destroyBlock calls dkMemBlockDestroy itself; letting the wrapper also do so
        // would destroy the block twice).
        DkMemBlock raw = static_cast<DkMemBlock>(block);
        static_cast<dk::MemBlock&>(block) = nullptr;
        g_dev->destroyBlock(raw);
    };
    services.log = [](const std::string& message) { logLine("%s", message.c_str()); };

    Deko3DLSFG::Config config;
    config.performance = performance;
    config.flowDenominator = flow;
    config.generatedFrames = 1;
    config.useFp16 = false;

    g_gen = Deko3DLSFG::CreateFrameGenerator(std::move(services), config, g_slots[slot].directory, genW, genH);
    g_genKey = {};
    if (!g_gen || g_gen->Failed()) {
        logLine("generator could not be created at %ux%u", genW, genH);
        g_gen.reset();
        g_genFailed = true;
        g_failKey = key;
        return false;
    }
    g_genKey = key;
    return true;
}

// Copy the offscreen real frame into a swapchain image and present it. Display thread only.
bool presentRealOnly(plume::Deko3DSwapChain* swapChain, plume::Deko3DTexture* realTexture, uint32_t dispW, uint32_t dispH) {
    uint32_t index = 0;
    if (!swapChain->acquireTexture(nullptr, &index)) {
        logLine("swapchain acquire for real frame failed");
        return false;
    }
    plume::RenderTexture* swapTexture = swapChain->getTexture(index);
    if (!swapTexture) {
        logLine("no swapchain texture for real frame");
        return false;
    }
    plume::Deko3DTexture* dst = static_cast<plume::Deko3DTexture*>(swapTexture);
    if (beginList()) {
        dkCmdBufBarrier(g_cmd.cmd, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_Shader);
        blit(g_cmd.cmd, realTexture->image, dispW, dispH, dst->image, dispW, dispH);
        dkCmdBufBarrier(g_cmd.cmd, DkBarrier_Full, DkInvalidateFlags_Image);
        submitList();
    }
    const bool presented = swapChain->present(index, nullptr, 0);
    if (presented) {
        CvnxSaltyNxPresent(dispW, dispH);  // real frame only, never the generated frame
    }
    return presented;
}

// One real frame from the RT64 present thread, handled on the display thread.
void handleTask(const Task& task) {
    plume::RenderDevice* renderDevice = static_cast<plume::RenderDevice*>(task.renderDevice);
    plume::RenderSwapChain* renderSwapChain = static_cast<plume::RenderSwapChain*>(task.swapChain);
    if (!renderDevice || !renderSwapChain || !task.realTexture) return;
    plume::Deko3DDevice* dev = static_cast<plume::Deko3DDevice*>(renderDevice);
    plume::Deko3DSwapChain* swapChain = static_cast<plume::Deko3DSwapChain*>(renderSwapChain);
    plume::Deko3DTexture* realTexture = static_cast<plume::Deko3DTexture*>(static_cast<plume::RenderTexture*>(task.realTexture));
    g_dev = dev;

    if (task.paused) {
        g_wasPaused = true;
    } else if (g_wasPaused) {
        g_wasPaused = false;
        if (g_gen) g_gen->Reset();
    }

    const uint32_t dispW = swapChain->width;
    const uint32_t dispH = swapChain->height;
    if (!dispW || !dispH || !realTexture) return;

    bool generate = task.generate && !task.paused;
    if (generate) {
        if (!ensureGenerator(task.performance, task.flow, dispW, dispH)) generate = false;
        else if (!ensureCmd()) generate = false;
    }
    if (!generate) {
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }

    const uint32_t genW = g_genKey.width;
    const uint32_t genH = g_genKey.height;
    const DkImage* input = g_gen->InputImage();
    if (!input) {
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }

    // 1. Feed the real frame to the generator and run the flow pass. Queue only; no wait.
    if (!beginList()) {
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }
    dkCmdBufBarrier(g_cmd.cmd, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_Shader);
    blit(g_cmd.cmd, realTexture->image, dispW, dispH, *input, genW, genH);
    const float timestamp = 0.5f;
    const uint32_t produced = g_gen->Generate(g_cmd.cmd, *input, genW, genH, &timestamp, 1);
    if (g_gen->Failed()) {
        logLine("generator failed during present");
        g_genFailed = true;
        g_failKey = g_genKey;
        destroyGenerator();
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }
    if (!submitList()) {
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }
    if (produced == 0) {
        // Warmup: show the real frame only.
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }

    const DkImage* generated = g_gen->GeneratedImage(0);
    if (!generated) {
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }

    // 2. Take a swapchain image for the generated frame. This waits on the display thread only.
    uint32_t genIndex = 0;
    if (!swapChain->acquireTexture(nullptr, &genIndex)) {
        logLine("swapchain acquire for generated frame failed");
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }
    plume::RenderTexture* genSwapTexture = swapChain->getTexture(genIndex);
    if (!genSwapTexture) {
        logLine("no swapchain texture for generated frame");
        presentRealOnly(swapChain, realTexture, dispW, dispH);
        return;
    }
    plume::Deko3DTexture* genSwap = static_cast<plume::Deko3DTexture*>(genSwapTexture);

    // 3. Draw the generated frame into that slot and present it.
    if (beginList()) {
        dkCmdBufBarrier(g_cmd.cmd, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_Shader);
        blit(g_cmd.cmd, *generated, genW, genH, genSwap->image, dispW, dispH);
        dkCmdBufBarrier(g_cmd.cmd, DkBarrier_Full, DkInvalidateFlags_Image);
        submitList();
    }
    swapChain->present(genIndex, nullptr, 0);

    // 4. Then show the real frame.
    presentRealOnly(swapChain, realTexture, dispW, dispH);
}

void displayLoop() {
    for (;;) {
        Task task;
        {
            std::unique_lock<std::mutex> lock(g_taskMutex);
            g_taskCond.wait(lock, [] { return g_stop || !g_tasks.empty(); });
            if (g_tasks.empty()) {
                if (g_stop) break;
                continue;
            }
            g_displayIdle.store(false, std::memory_order_relaxed);
            task = g_tasks.front();
            g_tasks.erase(g_tasks.begin());
        }
        handleTask(task);
        g_pending.fetch_sub(1, std::memory_order_relaxed);
        {
            std::lock_guard<std::mutex> lock(g_taskMutex);
            if (g_tasks.empty()) g_displayIdle.store(true, std::memory_order_relaxed);
        }
    }
    g_displayIdle.store(true, std::memory_order_relaxed);
}

void ensureDisplayThread() {
    std::lock_guard<std::mutex> lock(g_taskMutex);
    if (g_threadStarted) return;
    g_threadStarted = true;
    g_stop = false;
    g_displayIdle.store(false, std::memory_order_relaxed);
    g_displayThread = std::thread(displayLoop);
    logLine("display thread started");
}

}  // namespace

extern "C" int rs64_lsfg_swapchain_override(void* deviceVoid, void* swapChainVoid) {
    if (!deviceVoid || !swapChainVoid) return 0;
    const bool enabled = rs64::video::lsfg_mode() != 0 && rs64::video::frame_limit() == 30;
    if (enabled) {
        ensureDisplayThread();
        if (!g_threadStarted) return 0;
        const bool performance = rs64::video::lsfg_quality() == 0;
        updatePrepare(performance);
        return 1;
    }
    // Disabled: keep taking frames until the display thread has drained its queue, so the
    // normal RT64 swapchain path resumes with the swapchain idle.
    return (g_threadStarted && (g_pending.load(std::memory_order_relaxed) > 0 || !g_displayIdle.load(std::memory_order_relaxed))) ? 1 : 0;
}

extern "C" int rs64_lsfg_submit_real(void* deviceVoid, void* swapChainVoid, void* realTextureVoid, int slot) {
    if (!deviceVoid || !swapChainVoid || !realTextureVoid) return 0;
    const bool enabled = rs64::video::lsfg_mode() != 0 && rs64::video::frame_limit() == 30;
    const bool performance = rs64::video::lsfg_quality() == 0;
    const int qslot = performance ? 1 : 0;
    const char* state = rs64_state_current_id();
    const bool paused = (rs64_game_paused() != 0) || (state && std::strncmp(state, "menu", 4) == 0);
    const bool generate = enabled && !paused && g_slots[qslot].ready && !g_prepThreadRunning;
    Task task{ deviceVoid, swapChainVoid, realTextureVoid, slot, generate, performance,
               1u << rs64::video::lsfg_motion_detail(), paused };
    {
        std::lock_guard<std::mutex> lock(g_taskMutex);
        if (!g_threadStarted) return 0;
        // One task is the norm; a second only happens if the game runs ahead for a frame.
        // A full queue drops the frame instead of waiting on the game path.
        if (g_tasks.size() >= 2) return 0;
        g_tasks.push_back(task);
        g_pending.fetch_add(1, std::memory_order_relaxed);
    }
    g_taskCond.notify_one();
    return 1;
}

extern "C" void rs64_lsfg_shutdown(void) {
    {
        std::lock_guard<std::mutex> lock(g_taskMutex);
        g_stop = true;
        g_tasks.clear();
    }
    g_pending.store(0, std::memory_order_relaxed);
    g_taskCond.notify_all();
    if (g_threadStarted) {
        if (g_displayThread.joinable()) g_displayThread.join();
        g_threadStarted = false;
    }
    if (g_prepThreadRunning) {
        g_prepCancel.store(true, std::memory_order_relaxed);
        pthread_join(g_prepThread, nullptr);
        g_prepThreadRunning = false;
    }
    destroyGenerator();
    destroyCmd();
    g_dev = nullptr;
    g_genFailed = false;
    g_dllMissingLogged = false;
    for (auto& slot : g_slots) {
        slot.ready = false;
        slot.failed = false;
        slot.directory.clear();
    }
    g_wasPaused = false;
}
