//
// RT64
//

#pragma once

#include <vector>
#include "common/rt64_plume.h"

namespace RT64 {
    struct RenderWorker {
        RenderDevice *device = nullptr;
        std::string name;
        std::unique_ptr<RenderCommandQueue> commandQueue;
        std::unique_ptr<RenderCommandList> commandList;
        std::unique_ptr<RenderCommandFence> commandFence;
        // RogueSquadron64Recomp (Switch): optional command-list ring (ROGUESQ_FB_CMD_RING).
        // Spare lists/fences are swapped with the active ones on rotateRing(), so every
        // caller that records into commandList always sees the current slot.
        std::vector<std::unique_ptr<RenderCommandList>> ringLists;
        std::vector<std::unique_ptr<RenderCommandFence>> ringFences;
        std::vector<uint8_t> ringPending;
        size_t ringIndex = 0;
        bool activePending = false;

        RenderWorker(RenderDevice *device, const std::string &name, RenderCommandListType commandListType, bool highPriority = false);
        ~RenderWorker();
        void execute();
        void wait();
        void enableRing(int size);
        bool ringEnabled() const { return !ringLists.empty(); }
        void rotateRing();
        void waitRingAll();
    };

    // RAII convenience class for aiding opening, closing and execution of command lists inside a scope.

    struct RenderWorkerExecution {
        RenderWorker *worker;

        RenderWorkerExecution(RenderWorker *worker);
        ~RenderWorkerExecution();
    };
};
