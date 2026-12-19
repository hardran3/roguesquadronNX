//
// RT64
//
// Switch profiling: time the Gfx thread spends blocked in explicit waits, split by phase
// (display-list walk vs State::fullSync). A wait only counts while the calling thread is
// inside a PhaseScope; the Gfx thread sets the phase in process_hle_task and State::fullSync.
//

#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

namespace RT64 {
    struct WaitProf {
        enum class Cat : uint32_t { Worker, Uploader, TextureUpload, Queue, Pipeline, Count };
        enum class Phase : uint32_t { None = 0, Walk = 1, FullSync = 2 };

        static constexpr uint32_t CatCount = uint32_t(Cat::Count);
        static constexpr uint32_t PhaseCount = 3;

        struct Data {
            std::atomic<int64_t> ns[CatCount][PhaseCount]{};
        };

        static Data &data();
        static uint32_t &phase();

        struct PhaseScope {
            uint32_t prev;
            explicit PhaseScope(Phase p) : prev(phase()) { phase() = uint32_t(p); }
            ~PhaseScope() { phase() = prev; }
        };

        struct Scope {
            Cat cat;
            uint32_t p;
            std::chrono::steady_clock::time_point t0;
            explicit Scope(Cat c) : cat(c), p(phase()) {
                if (p != 0) {
                    t0 = std::chrono::steady_clock::now();
                }
            }
            ~Scope() {
                if (p != 0) {
                    const int64_t ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
                    data().ns[uint32_t(cat)][p].fetch_add(ns, std::memory_order_relaxed);
                }
            }
        };
    };
}
