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
        fprintf(stderr, "worker-dbg: name=%s cl=%p\n", name.c_str(), (void *)commandList.get());
        fflush(stderr);
#ifdef __SWITCH__
        plume::Rs64TagCommandList(commandList.get(), name.c_str());
#endif
    }

    RenderWorker::~RenderWorker() { }

    void RenderWorker::execute() {
        commandQueue->executeCommandLists(commandList.get(), commandFence.get());
    }

    void RenderWorker::wait() {
#ifdef __SWITCH__
        WaitProf::Scope waitScope(WaitProf::Cat::Worker);
#endif
        commandQueue->waitForCommandFence(commandFence.get());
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