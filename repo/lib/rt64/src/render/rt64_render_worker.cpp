//
// RT64
//

#include "rt64_render_worker.h"
#include <stdio.h>
#ifdef __SWITCH__
#include "contrib/plume/plume_deko3d.h"
#include "common/rt64_wait_prof.h"
#endif

namespace RT64 {
    // RenderWorker

    RenderWorker::RenderWorker(RenderDevice *device, const std::string &name, RenderCommandListType commandListType, bool highPriority) {
        assert(device != nullptr);

        this->device = device;
        this->name = name;

        commandQueue = highPriority ? device->createHighPriorityCommandQueue(commandListType) : device->createCommandQueue(commandListType);
        commandList = commandQueue->createCommandList();
        commandFence = device->createCommandFence();
#ifdef __SWITCH__
        plume::Rs64TagCommandList(commandList.get(), name.c_str());
#endif
    }

    RenderWorker::~RenderWorker() { }

    void RenderWorker::execute() {
        commandQueue->executeCommandLists(commandList.get(), commandFence.get());
        activePending = true;
    }

    void RenderWorker::wait() {
#ifdef __SWITCH__
        WaitProf::Scope waitScope(WaitProf::Cat::Worker);
#endif
        commandQueue->waitForCommandFence(commandFence.get());
        activePending = false;
    }

    void RenderWorker::enableRing(int size) {
        if ((size < 2) || !ringLists.empty()) {
            return;
        }

        for (int i = 1; i < size; i++) {
            std::unique_ptr<RenderCommandList> list = commandQueue->createCommandList();
            std::unique_ptr<RenderCommandFence> fence = device->createCommandFence();
#ifdef __SWITCH__
            plume::Rs64TagCommandList(list.get(), name.c_str());
#endif
            ringLists.push_back(std::move(list));
            ringFences.push_back(std::move(fence));
        }

        ringPending.assign(ringLists.size(), 0);
        ringIndex = 0;
    }

    void RenderWorker::rotateRing() {
        if (ringLists.empty()) {
            return;
        }

        ringIndex = (ringIndex + 1) % ringLists.size();
        if (ringPending[ringIndex]) {
#ifdef __SWITCH__
            WaitProf::Scope waitScope(WaitProf::Cat::Worker);
#endif
            commandQueue->waitForCommandFence(ringFences[ringIndex].get());
            ringPending[ringIndex] = 0;
        }

        commandList.swap(ringLists[ringIndex]);
        commandFence.swap(ringFences[ringIndex]);
        ringPending[ringIndex] = activePending ? 1 : 0;
        activePending = false;
    }

    void RenderWorker::waitRingAll() {
        for (size_t i = 0; i < ringFences.size(); i++) {
            if (ringPending[i]) {
                commandQueue->waitForCommandFence(ringFences[i].get());
                ringPending[i] = 0;
            }
        }

        if (activePending) {
            commandQueue->waitForCommandFence(commandFence.get());
            activePending = false;
        }
    }

    // RenderWorkerExecution

    RenderWorkerExecution::RenderWorkerExecution(RenderWorker *worker) {
        assert(worker != nullptr);

        this->worker = worker;
        worker->commandList->begin();
    }

    RenderWorkerExecution::~RenderWorkerExecution() {
        worker->commandList->end();
        worker->execute();
        worker->wait();
    }
};
