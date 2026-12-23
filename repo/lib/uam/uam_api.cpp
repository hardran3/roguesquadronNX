// uam_api.h on top of uam's DekoCompiler (one thread only, see the header)
#include "uam_api.h"

#include "compiler_iface.h"
#include "uam_log.h"

namespace uam {
namespace {

void append_log(const char* msg, void* user) {
    static_cast<std::string*>(user)->append(msg);
}

pipeline_stage to_pipeline_stage(Stage s) {
    switch (s) {
        case Stage::Vertex: return pipeline_stage_vertex;
        case Stage::TessCtrl: return pipeline_stage_tess_ctrl;
        case Stage::TessEval: return pipeline_stage_tess_eval;
        case Stage::Geometry: return pipeline_stage_geometry;
        case Stage::Fragment: return pipeline_stage_fragment;
        case Stage::Compute: return pipeline_stage_compute;
    }
    return pipeline_stage_fragment;
}

std::recursive_mutex g_compilerMutex;
bool g_initialized = false;
bool g_resident = false;

}  // namespace

std::recursive_mutex &compilerMutex() {
    return g_compilerMutex;
}

void init(bool resident_frontend) {
    std::lock_guard<std::recursive_mutex> lock(g_compilerMutex);
    if (!g_initialized) {
        glsl_frontend_init();
        g_initialized = true;
    }
    g_resident = resident_frontend;
    DekoCompiler::SetFrontendResident(resident_frontend);
}

void shutdown() {
    std::lock_guard<std::recursive_mutex> lock(g_compilerMutex);
    if (g_resident) glsl_frontend_exit();
    g_resident = false;
    g_initialized = false;
    DekoCompiler::SetFrontendResident(false);
}

extern "C" void nv50_ir_set_banjo_flags(unsigned flags);
extern "C" unsigned nv50_ir_get_banjo_flags();

void setBanjoFlags(unsigned flags) {
    std::lock_guard<std::recursive_mutex> lock(g_compilerMutex);
    nv50_ir_set_banjo_flags(flags);
}

Result compile(Stage stage, const char* glsl) {
    std::lock_guard<std::recursive_mutex> lock(g_compilerMutex);
    Result r;
    uam_set_log_callback(append_log, &r.log);
    {
        // banjo-nx (2026-10-18): CompileBest, the same choice as the PC tool's (the DKSH cache)
        std::unique_ptr<DekoCompiler> c = glsl ? DekoCompiler::CompileBest(to_pipeline_stage(stage), glsl, 3) : nullptr;
        r.ok = c != nullptr;
        if (r.ok) c->WriteDksh(r.dksh);
    }
    uam_set_log_callback(nullptr, nullptr);
    return r;
}

// mk9-nx (2026-10-24; port 56): see uam_api.h. The passes' flags are the uam thread's (one compile at a time).
Result compileFast(Stage stage, const char* glsl) {
    std::lock_guard<std::recursive_mutex> lock(g_compilerMutex);
    const unsigned flags = nv50_ir_get_banjo_flags();
    nv50_ir_set_banjo_flags(flags & ~16u);
    Result r = compile(stage, glsl);
    nv50_ir_set_banjo_flags(flags);
    return r;
}

}  // namespace uam
