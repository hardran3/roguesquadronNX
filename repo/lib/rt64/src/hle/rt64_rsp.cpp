//
// RT64
//

#include "rt64_rsp.h"
#include "common/rt64_rs64_env.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <chrono>

#include "../include/rt64_extended_gbi.h"
#include "common/rt64_common.h"
#include "common/rt64_math.h"
#include "gbi/rt64_f3d.h"
#include "shared/rt64_rsp_fog.h"

#include "rt64_interpreter.h"
#include "rt64_state.h"

//#define LOG_SPECIAL_MATRIX_OPERATIONS

namespace RT64 {
    // RSP

    constexpr float DepthRange = 1024.0f;

    // Run 162/163: face draw-push (`drawIndexedTriPair`) profile accumulators. Log only, on with ROGUESQ_LOG_FACE_PROF=1.
    // begin/clip/chk/emit/fall are the run 162 parts; bfb..btail split beginTriBatch; the r* fields count the first
    // pairFast failure reason per call (noclip = clipFast or flags pointer, tile = tileCount>1, scis = no scissor,
    // far/near/guard = clip flag bit, world = worldIndices differ, wrap = wrap-drop bound).
    struct TriPairAcc {
        uint64_t n = 0, fast = 0, fall = 0, wide = 0, begin = 0, clip = 0, chk = 0, emit = 0, fallNs = 0;
        uint64_t bfb = 0, bproj = 0, btex = 0, bds = 0, btail = 0, bflush = 0, bdsload = 0;
        uint64_t rNoClipFast = 0, rTile = 0, rScis = 0, rFlagFar = 0, rFlagNear = 0, rFlagGuard = 0, rWorld = 0, rWrap = 0;
    };
    static TriPairAcc g_tpAcc;
    static bool g_tpInPair = false;

    RSP::RSP(State *state) {
        this->state = state;

        NoN = false;
        cullBothMask = 0;
        cullFrontMask = 0;
        projMask = 0;
        loadMask = 0;
        pushMask = 0;
        shadingSmoothMask = 0;

        segments.fill(0);
        reset();
    }

    void RSP::reset() {
        modelMatrixStackSize = 1;
        projectionMatrixStackSize = 1;
        viewportStackSize = 1;
        geometryModeStackSize = 1;
        otherModeStackSize = 1;
        modelMatrixStack.fill(hlslpp::float4x4(0.0f));
        modelMatrixSegmentedAddressStack.fill(0);
        modelMatrixPhysicalAddressStack.fill(0);
        viewMatrixStack[0] = hlslpp::float4x4(0.0f);
        projMatrixStack[0] = hlslpp::float4x4(0.0f);
        viewProjMatrixStack[0] = hlslpp::float4x4(0.0f);
        invViewProjMatrixStack[0] = hlslpp::float4x4(0.0f);
        vertices.fill({});
        indices.fill(0);
        used.reset();
        lights.fill({});
        segments.fill(0);
        viewportStack[0] = {};
        clipRatios[0] = 1;
        clipRatios[1] = 1;
        clipRatios[2] = -1;
        clipRatios[3] = -1;
        textureState = {};
        curViewProjIndex = 0;
        curTransformIndex = 0;
        curFogIndex = 0;
        curLightIndex = 0;
        curLightCount = 0;
        curLookAtIndex = 0;
        projectionIndex = -1;
        projectionMatrixChanged = false;
        projectionMatrixInversed = false;
        viewportChanged = false;
        modelViewProjMatrix = hlslpp::float4x4(0.0f);
        modelViewProjChanged = false;
        modelViewProjInserted = false;
        lightCount = 0;
        lightsChanged = false;
        vertexFogIndex = 0;
        vertexLightIndex = 0;
        vertexLightCount = 0;
        vertexLookAtIndex = 0;
        vertexColorPDAddress = 0;
        fog.mul = 0.0f;
        fog.offset = 0.0f;
        fog.tailEnd = 0.0f;
        fog.radial = 0.0f;
        lookAt.x = { 0.0f, 0.0f, 0.0f };
        lookAt.y = { 0.0f, 0.0f, 0.0f };
        otherModeStack[0].L = 0x0;
        otherModeStack[0].H = 0x080CFF;
        geometryModeStack[0] = G_CLIPPING;
        fogChanged = true;
        lookAtChanged = true;

        clearExtended();
    }

    constexpr uint32_t ExtendedMask = 0x80000000U;

    // Masks addresses as the RSP DMA hardware would.
    template<uint32_t mask> uint32_t RSP::maskPhysicalAddress(uint32_t address) {
        if (state->extended.extendRDRAM && ((address & ExtendedMask) == ExtendedMask)) {
            return address - ExtendedMask;
        }
        else {
            return address & mask;
        }
    }

    // Performs a lookup in the segment table to convert the given address.
    uint32_t RSP::fromSegmented(uint32_t segAddress) {
        if (state->extended.extendRDRAM && ((segAddress & ExtendedMask) == ExtendedMask)) {
            return segAddress;
        }
        else {
            return segments[((segAddress) >> 24) & 0x0F] + ((segAddress) & 0x00FFFFFF);
        }
    }

    // Converts the given segmented address and then applies the RSP DMA physical address mask.
    // Used in cases where the RSP performs a DMA with a segmented address as the input. 
    uint32_t RSP::fromSegmentedMasked(uint32_t segAddress) {
        return maskPhysicalAddress<0x00FFFFF8>(fromSegmented(segAddress));
    }

    uint32_t RSP::fromSegmentedMaskedPD(uint32_t segAddress) {
        return maskPhysicalAddress<0x00FFFFFC>(fromSegmented(segAddress));
    }

    void RSP::setSegment(uint32_t seg, uint32_t address) {
        assert(seg < RSP_MAX_SEGMENTS);
        segments[seg] = address;
    }

    void RSP::matrixCommon(const hlslpp::float4x4 &floatMatrix, uint32_t address, uint8_t params) {
        // Projection matrix.
        hlslpp::float4x4 &viewMatrix = viewMatrixStack[projectionMatrixStackSize - 1];
        hlslpp::float4x4 &projMatrix = projMatrixStack[projectionMatrixStackSize - 1];
        hlslpp::float4x4 &viewProjMatrix = viewProjMatrixStack[projectionMatrixStackSize - 1];
        uint32_t &projectionMatrixSegmentedAddress = projectionMatrixSegmentedAddressStack[projectionMatrixStackSize - 1];
        uint32_t &projectionMatrixPhysicalAddress = projectionMatrixPhysicalAddressStack[projectionMatrixStackSize - 1];
        if (params & projMask) {
            if (params & loadMask) {
                viewProjMatrix = floatMatrix;

                if (isMatrixViewProj(floatMatrix)) {
                    matrixDecomposeViewProj(floatMatrix, viewMatrix, projMatrix);
                }
                else {
                    projMatrix = floatMatrix;
                    viewMatrix = hlslpp::float4x4::identity();
                }
            }
            else {
                viewProjMatrix = hlslpp::mul(floatMatrix, viewProjMatrix);

                if (isMatrixAffine(floatMatrix) && !isMatrixIdentity(floatMatrix)) {
                    viewMatrix = hlslpp::mul(floatMatrix, viewMatrix);
                }
                else {
                    projMatrix = hlslpp::mul(floatMatrix, projMatrix);
                }
            }

            projectionMatrixSegmentedAddress = address;
            projectionMatrixPhysicalAddress = fromSegmentedMasked(address);
            projectionMatrixChanged = true;
            projectionMatrixInversed = false;
        }
        // Modelview matrix.
        else {
            if ((params & pushMask) && (modelMatrixStackSize < RSP_MATRIX_STACK_SIZE)) {
                modelMatrixStackSize++;
                modelMatrixStack[modelMatrixStackSize - 1] = modelMatrixStack[modelMatrixStackSize - 2];
            }

            if (params & loadMask) {
                modelMatrixStack[modelMatrixStackSize - 1] = floatMatrix;
            }
            else {
                modelMatrixStack[modelMatrixStackSize - 1] = hlslpp::mul(floatMatrix, modelMatrixStack[modelMatrixStackSize - 1]);
            }

            modelMatrixSegmentedAddressStack[modelMatrixStackSize - 1] = address;
            modelMatrixPhysicalAddressStack[modelMatrixStackSize - 1] = fromSegmentedMasked(address);
        }

        modelViewProjChanged = true;
    }

    void RSP::matrix(uint32_t address, uint8_t params) {
        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const FixedMatrix *fixedMatrix = reinterpret_cast<FixedMatrix *>(state->fromRDRAM(rdramAddress));
        const hlslpp::float4x4 floatMatrix = fixedMatrix->toMatrix4x4();
        matrixCommon(floatMatrix, address, params);
    }

    void RSP::matrixFloat(uint32_t address, uint8_t params) {
        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const float *floats = reinterpret_cast<float *>(state->fromRDRAM(rdramAddress));
        const hlslpp::float4x4 floatMatrix(
            floats[0], floats[1], floats[2], floats[3],
            floats[4], floats[5], floats[6], floats[7],
            floats[8], floats[9], floats[10], floats[11],
            floats[12], floats[13], floats[14], floats[15]
        );

        matrixCommon(floatMatrix, address, params);
    }

    void RSP::popMatrix(uint32_t count) {
        while (count--) {
            if (modelMatrixStackSize > 1) {
                modelMatrixStackSize--;
                modelViewProjChanged = true;
            }
        }
    }

    void RSP::pushProjectionMatrix() {
        if (projectionMatrixStackSize < RSP_EXTENDED_STACK_SIZE) {
            viewMatrixStack[projectionMatrixStackSize] = viewMatrixStack[projectionMatrixStackSize - 1];
            projMatrixStack[projectionMatrixStackSize] = projMatrixStack[projectionMatrixStackSize - 1];
            viewProjMatrixStack[projectionMatrixStackSize] = viewProjMatrixStack[projectionMatrixStackSize - 1];
            invViewProjMatrixStack[projectionMatrixStackSize] = invViewProjMatrixStack[projectionMatrixStackSize - 1];
            projectionMatrixSegmentedAddressStack[projectionMatrixStackSize] = projectionMatrixSegmentedAddressStack[projectionMatrixStackSize - 1];
            projectionMatrixPhysicalAddressStack[projectionMatrixStackSize] = projectionMatrixPhysicalAddressStack[projectionMatrixStackSize - 1];
            projectionMatrixStackSize++;
        }
    }

    void RSP::popProjectionMatrix() {
        if (projectionMatrixStackSize > 1) {
            projectionMatrixStackSize--;
            modelViewProjChanged = true;
            projectionMatrixChanged = true;
            projectionMatrixInversed = false;
        }
    }
    
    void RSP::insertMatrix(uint32_t address, uint32_t value) {
#   ifdef LOG_SPECIAL_MATRIX_OPERATIONS
        RT64_LOG_PRINTF("RSP::insertMatrix(dst %u, value %u)", dst, value);
#   endif

        // We assume unaligned addresses or overlapping is impossible until we have verification
        // from the microcode itself if this is allowed or not due to how much more complex
        // the implementation could get.
        assert(((address & 0x3) == 0) && "Unaligned addresses for insert matrix are not currently supported.");

        // Copies a 32-bit value into the location occupied by the fixed point matrices.
        const uint16_t MatrixSize = 0x40;
        const uint16_t FractionalMatrixAddress = MatrixSize / 2;
        const uint16_t ModelAddress = 0x0;
        const uint16_t ViewProjAddress = ModelAddress + MatrixSize;
        const uint16_t ModelViewProjAddress = ViewProjAddress + MatrixSize;

        // According to the microcode, the address requires this kind of wrapping
        // to access the real destination.
        uint32_t dstAddr = (address + ModelViewProjAddress) & 0xFFFFU;

        // Figure out which matrix should be modified and compute a relative address to it.
        uint32_t relAddr = 0;
        hlslpp::float4x4 *dstMat = nullptr;
        hlslpp::float4x4 &viewProjMatrix = viewProjMatrixStack[projectionMatrixStackSize - 1];
        if (dstAddr >= (ModelViewProjAddress + MatrixSize)) {
            assert(false && "Undefined behavior due to destination address extending outside of the allowed bounds.");
            return;
        }
        if (dstAddr >= ModelViewProjAddress) {
            dstMat = &modelViewProjMatrix;
            relAddr = dstAddr - ModelViewProjAddress;
            modelViewProjInserted = true;
        }
        else if (dstAddr >= ViewProjAddress) {
            dstMat = &viewProjMatrix;
            relAddr = dstAddr - ViewProjAddress;
            projectionMatrixChanged = true;
            projectionMatrixInversed = false;
        }
        else if (dstAddr >= ModelAddress) {
            dstMat = &modelMatrixStack[modelMatrixStackSize - 1];
            relAddr = dstAddr - ModelAddress;
        }

        // Modify two fractional parts or two integer parts.
        const bool modifyFractional = relAddr >= FractionalMatrixAddress;
        if (modifyFractional) {
            relAddr -= FractionalMatrixAddress;
        }

        const uint32_t index = relAddr / 2;
        const uint32_t row = index / 4;
        const uint32_t column = index % 4;
        if (modifyFractional) {
            FixedMatrix::modifyMatrix4x4Fraction(*dstMat, row, column, uint16_t((value >> 16U) & 0xFFFFU));
            FixedMatrix::modifyMatrix4x4Fraction(*dstMat, row, column + 1, uint16_t(value & 0xFFFFU));
        }
        else {
            FixedMatrix::modifyMatrix4x4Integer(*dstMat, row, column, int16_t((value >> 16) & 0xFFFF));
            FixedMatrix::modifyMatrix4x4Integer(*dstMat, row, column + 1, int16_t(value & 0xFFFF));
        }
    }

    void RSP::forceMatrix(uint32_t address) {
#   ifdef LOG_SPECIAL_MATRIX_OPERATIONS
        RT64_LOG_PRINTF("RSP::forceMatrix(0x%08X)", address);
#   endif

        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const FixedMatrix *fixedMatrix = reinterpret_cast<FixedMatrix *>(state->fromRDRAM(rdramAddress));
        modelViewProjMatrix = fixedMatrix->toMatrix4x4();
        modelViewProjInserted = true;
        modelViewProjChanged = false;
    }

    static void setExtendedMatrixFloat(RSP &rsp, uint32_t address, hlslpp::float4x4 &matrix, hlslpp::float4x4 &invMatrix) {
        const uint32_t rdramAddress = rsp.fromSegmentedMasked(address);
        const float *floatMatrix = reinterpret_cast<float *>(rsp.state->fromRDRAM(rdramAddress));
        for (uint32_t j = 0; j < 4; j++) {
            for (uint32_t i = 0; i < 4; i++) {
                matrix[j][i] = floatMatrix[j * 4 + i];
            }
        }

        invMatrix = hlslpp::inverse(matrix);

        rsp.extended.viewProjMatrix = hlslpp::mul(rsp.extended.viewMatrix, rsp.extended.projMatrix);
        rsp.extended.invViewProjMatrix = hlslpp::inverse(rsp.extended.viewProjMatrix);
        rsp.projectionMatrixChanged = true;
        rsp.modelViewProjChanged = true;
    }

    void RSP::setProjectionMatrixFloat(uint32_t address) {
        setExtendedMatrixFloat(*this, address, extended.projMatrix, extended.invProjMatrix);
    }

    void RSP::setViewMatrixFloat(uint32_t address) {
        setExtendedMatrixFloat(*this, address, extended.viewMatrix, extended.invViewMatrix);
    }

    void RSP::computeModelViewProj() {
        const hlslpp::float4x4 &viewProjMatrix = viewProjMatrixStack[projectionMatrixStackSize - 1];
        modelViewProjMatrix = hlslpp::mul(modelMatrixStack[modelMatrixStackSize - 1], viewProjMatrix);
        modelViewProjInserted = false;
        modelViewProjChanged = false;
    }

    void RSP::specialComputeModelViewProj() {
#   ifdef LOG_SPECIAL_MATRIX_OPERATIONS
        RT64_LOG_PRINTF("RSP::specialComputeModelViewProj()");
#   endif

        computeModelViewProj();
    }

    void RSP::setModelViewProjChanged(bool changed) {
#   ifdef LOG_SPECIAL_MATRIX_OPERATIONS
        RT64_LOG_PRINTF("RSP::setModelViewProjChanged(%d)", changed);
#   endif

        modelViewProjChanged = changed;
    }

    void RSP::setVertex(uint32_t address, uint32_t vtxCount, uint32_t dstIndex) {
        if ((dstIndex >= RSP_MAX_VERTICES) || ((dstIndex + vtxCount) > RSP_MAX_VERTICES)) {
            assert(false && "Vertex indices are not valid. DL is possibly corrupted.");
            return;
        }

        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const Vertex *dlVerts = reinterpret_cast<const Vertex *>(state->fromRDRAM(rdramAddress));
        memcpy(&vertices[dstIndex], dlVerts, sizeof(Vertex) * vtxCount);
        setVertexCommon<true, sizeof(Vertex)>(rdramAddress, dstIndex, dstIndex + vtxCount);
    }

    bool RSP::extendedVertexSegmentsActive() const {
        for (bool enabled : extended.vertexSegmentEnabled) {
            if (enabled) {
                return true;
            }
        }
        return false;
    }

    // F5 0x04 vertex batches only feed the face commands (they are never drawn directly), so keep the
    // cache slots and transform metadata without appending vertices to the draw data or transforming them on the CPU.
    void RSP::setVertexCacheOnly(uint32_t address, uint32_t vtxCount, uint32_t dstIndex) {
        if ((dstIndex >= RSP_MAX_VERTICES) || ((dstIndex + vtxCount) > RSP_MAX_VERTICES)) {
            return;
        }
        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const Vertex *dlVerts = reinterpret_cast<const Vertex *>(state->fromRDRAM(rdramAddress));
        memcpy(&vertices[dstIndex], dlVerts, sizeof(Vertex) * vtxCount);
        prepareVertexEmit();
    }

    // Appends a face whose model-space attributes are already expanded (Switch F5 face fast path).
    // The GPU worker transforms them with the current world/view-proj matrices, as it does for every vertex.
    void RSP::appendFaceModelSpace(const float *pos, const float *tc, const uint8_t *col, uint32_t n, uint32_t dstIndex) {
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        prepareVertexEmit();
        auto &drawData = workload.drawData;
        const uint32_t globalIndex = drawData.vertexCount();
        const uint32_t newCount = globalIndex + n;
        drawData.posFloats.resize(size_t(newCount) * 3);
        drawData.velFloats.resize(size_t(newCount) * 3);
        drawData.tcFloats.resize(size_t(newCount) * 2);
        drawData.tcVelFloats.resize(size_t(newCount) * 2);
        drawData.normColBytes.resize(size_t(newCount) * 4);
        drawData.viewProjIndices.resize(newCount);
        drawData.worldIndices.resize(newCount);
        drawData.fogIndices.resize(newCount);
        drawData.lightIndices.resize(newCount);
        drawData.lightCounts.resize(newCount);
        drawData.lookAtIndices.resize(newCount);
        auto &posFloats = drawData.posFloats;
        auto &velFloats = drawData.velFloats;
        auto &tcFloats = drawData.tcFloats;
        auto &tcVelFloats = drawData.tcVelFloats;
        auto &normColBytes = drawData.normColBytes;
        for (uint32_t k = 0; k < n; k++) {
            const uint32_t gi = globalIndex + k;
            const uint32_t i = dstIndex + k;
            posFloats[gi * 3 + 0] = pos[k * 3 + 0];
            posFloats[gi * 3 + 1] = pos[k * 3 + 1];
            posFloats[gi * 3 + 2] = pos[k * 3 + 2];
            velFloats[gi * 3 + 0] = 0.0f;
            velFloats[gi * 3 + 1] = 0.0f;
            velFloats[gi * 3 + 2] = 0.0f;
            tcFloats[gi * 2 + 0] = tc[k * 2 + 0];
            tcFloats[gi * 2 + 1] = tc[k * 2 + 1];
            tcVelFloats[gi * 2 + 0] = 0.0f;
            tcVelFloats[gi * 2 + 1] = 0.0f;
            normColBytes[gi * 4 + 0] = col[k * 4 + 0];
            normColBytes[gi * 4 + 1] = col[k * 4 + 1];
            normColBytes[gi * 4 + 2] = col[k * 4 + 2];
            normColBytes[gi * 4 + 3] = col[k * 4 + 3];
            drawData.viewProjIndices[gi] = curViewProjIndex;
            drawData.worldIndices[gi] = curTransformIndex;
            drawData.fogIndices[gi] = curFogIndex;
            drawData.lightIndices[gi] = curLightIndex;
            drawData.lightCounts[gi] = curLightCount;
            drawData.lookAtIndices[gi] = curLookAtIndex;
            indices[i] = gi;
            used[i] = false;
        }
    }

    // Loads vertices already in host memory (native F5 terrain grid): avoids the RDRAM scratch round trip.
    // Extended vertex segments are not used on this path, so no RDRAM address is needed.
    void RSP::setVertexData(const Vertex *dlVerts, uint32_t vtxCount, uint32_t dstIndex) {
        if ((dstIndex >= RSP_MAX_VERTICES) || ((dstIndex + vtxCount) > RSP_MAX_VERTICES)) {
            assert(false && "Vertex indices are not valid. DL is possibly corrupted.");
            return;
        }

        memcpy(&vertices[dstIndex], dlVerts, sizeof(Vertex) * vtxCount);
        setVertexCommon<true, sizeof(Vertex)>(0, dstIndex, dstIndex + vtxCount);
    }
    
    void RSP::setVertexPD(uint32_t address, uint32_t vtxCount, uint32_t dstIndex) {
        if ((dstIndex >= RSP_MAX_VERTICES) || ((dstIndex + vtxCount) > RSP_MAX_VERTICES)) {
            assert(false && "Vertex indices are not valid. DL is possibly corrupted.");
            return;
        }

        const uint32_t rdramAddress = fromSegmentedMaskedPD(address);
        const VertexPD *dlVerts = reinterpret_cast<const VertexPD *>(state->fromRDRAM(rdramAddress));
        for (uint32_t i = 0; i < vtxCount; i++) {
            Vertex &dst = vertices[dstIndex + i];
            const VertexPD &src = dlVerts[i];
            const uint8_t *col = state->fromRDRAM(vertexColorPDAddress + (src.ci & 0xFFU));
            dst.x = src.x;
            dst.y = src.y;
            dst.z = src.z;
            dst.s = src.s;
            dst.t = src.t;
            dst.color.r = col[3];
            dst.color.g = col[2];
            dst.color.b = col[1];
            dst.color.a = col[0];
        }

        setVertexCommon<true, sizeof(VertexPD)>(rdramAddress, dstIndex, dstIndex + vtxCount);
    }

    void RSP::setVertexEXV1(uint32_t address, uint32_t vtxCount, uint32_t dstIndex) {
        if ((dstIndex >= RSP_MAX_VERTICES) || ((dstIndex + vtxCount) > RSP_MAX_VERTICES)) {
            assert(false && "Vertex indices are not valid. DL is possibly corrupted.");
            return;
        }

        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const VertexEXV1 *dlVerts = reinterpret_cast<const VertexEXV1 *>(state->fromRDRAM(rdramAddress));
        auto &velFloats = workload.drawData.velFloats;
        auto &tcVelFloats = workload.drawData.tcVelFloats;
        for (uint32_t i = 0; i < vtxCount; i++) {
            const VertexEXV1 &src = dlVerts[i];
            velFloats.emplace_back(float(src.v.x - src.xp));
            velFloats.emplace_back(float(src.v.y - src.yp));
            velFloats.emplace_back(float(src.v.z - src.zp));
            tcVelFloats.emplace_back(0.0f);
            tcVelFloats.emplace_back(0.0f);
            vertices[dstIndex + i] = src.v;
        }

        setVertexCommon<false, sizeof(VertexEXV1)>(rdramAddress, dstIndex, dstIndex + vtxCount);
    }

    void RSP::setVertexColorPD(uint32_t address) {
        vertexColorPDAddress = fromSegmentedMasked(address);
    }

    void RSP::setVertexSegmentV1(bool isEnabled, uint32_t vertexElement, uint32_t vertexAddress, uint32_t baseSegmentAddress) {
        extended.vertexAddresses[vertexElement] = vertexAddress;
        extended.baseSegmentAddresses[vertexElement] = baseSegmentAddress;
        extended.vertexSegmentEnabled[vertexElement] = isEnabled;
    }

    Projection::Type RSP::getCurrentProjectionType() const {
        const hlslpp::float4x4 &projMatrix = projMatrixStack[projectionMatrixStackSize - 1];
        const bool perspProj = (projMatrix[3][3] == 0.0f) && (abs(projMatrix[1][1]) > 1e-6f);
        if (perspProj) {
            return Projection::Type::Perspective;
        }
        else {
            return Projection::Type::Orthographic;
        }
    }
    
    void RSP::addCurrentProjection(Projection::Type type) {
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        if (extended.viewProjMatrixIdStackChanged) {
            extended.curViewProjMatrixIdGroupIndex = int(workload.drawData.transformGroups.size());
            workload.drawData.transformGroups.emplace_back(extended.viewProjMatrixIdStack[extended.viewProjMatrixIdStackSize - 1]);
            extended.viewProjMatrixIdStackChanged = false;
        }

        FramebufferPair &fbPair = workload.fbPairs[workload.currentFramebufferPairIndex()];
        if (projectionMatrixChanged || viewportChanged) {
            DrawData &drawData = workload.drawData;
            uint32_t transformsIndex = uint32_t(drawData.viewTransforms.size());
            curViewProjIndex = transformsIndex;

            uint32_t physicalAddress = projectionMatrixPhysicalAddressStack[projectionMatrixStackSize - 1];
            workload.physicalAddressTransformMap.emplace(physicalAddress, uint32_t(drawData.viewProjTransformGroups.size()));
            drawData.viewTransforms.emplace_back(hlslpp::mul(extended.invViewMatrix, viewMatrixStack[projectionMatrixStackSize - 1]));
            drawData.projTransforms.emplace_back(hlslpp::mul(extended.invProjMatrix, projMatrixStack[projectionMatrixStackSize - 1]));
            drawData.viewProjTransforms.emplace_back(hlslpp::mul(extended.invViewProjMatrix, viewProjMatrixStack[projectionMatrixStackSize - 1]));
            drawData.viewProjTransformGroups.emplace_back(extended.curViewProjMatrixIdGroupIndex);
            drawData.rspViewports.emplace_back(viewportStack[viewportStackSize - 1]);
            drawData.viewportOrigins.emplace_back(extended.viewportOriginStack[viewportStackSize - 1]);

            for (uint32_t j = 0; j < 4; j++) {
                drawData.viewportClipRatios.emplace_back(clipRatios[j]);
            }

            projectionMatrixChanged = false;
            viewportChanged = false;
        }

        projectionIndex = fbPair.changeProjection(curViewProjIndex, type);
    }

    template<uint32_t floatCount, uint32_t vertexSize>
    void RSP::readExtendedVertexSegment(uint32_t rdramAddress, uint32_t dstIndex, uint32_t dstMax, uint32_t globalIndex, uint32_t vertexElement, std::vector<float> &floatsVector) {
        if (!extended.vertexSegmentEnabled[vertexElement]) {
            return;
        }

        uint32_t vertexRdramAddress = fromSegmentedMasked(extended.vertexAddresses[vertexElement]);
        uint32_t baseRdramAddress = fromSegmentedMasked(extended.baseSegmentAddresses[vertexElement]);
        float *vertexFloats = (float *)(state->fromRDRAM(vertexRdramAddress));
        uint32_t j = globalIndex * floatCount;
        uint32_t k = ((rdramAddress - baseRdramAddress) / vertexSize) * floatCount;
        for (uint32_t i = dstIndex; i < dstMax; i++) {
            for (uint32_t f = 0; f < floatCount; f++) {
                floatsVector[j++] = vertexFloats[k++];
            }
        }
    }

    void RSP::prepareVertexEmit() {
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];

        if (extended.modelMatrixIdStackChanged) {
            const int stackIndex = extended.modelMatrixIdStackSize - 1;
            extended.curModelMatrixIdGroupIndex = int(workload.drawData.transformGroups.size());
            workload.drawData.transformGroups.emplace_back(extended.modelMatrixIdStack[stackIndex]);
            extended.modelMatrixIdStackChanged = false;
        }
        
        // ModelViewProj is only updated when a vertex is processed and the flag is enabled.
        auto &worldTransforms = workload.drawData.worldTransforms;
        auto &worldTransformGroups = workload.drawData.worldTransformGroups;
        auto &worldTransformSegmentedAddresses = workload.drawData.worldTransformSegmentedAddresses;
        auto &worldTransformPhysicalAddresses = workload.drawData.worldTransformPhysicalAddresses;
        auto &worldTransformVertexIndices = workload.drawData.worldTransformVertexIndices;
        bool addWorldTransform = (modelViewProjChanged || modelViewProjInserted);
        if (modelViewProjChanged) {
            computeModelViewProj();
            curTransformIndex = static_cast<uint16_t>(worldTransforms.size());
            worldTransforms.emplace_back(hlslpp::mul(modelMatrixStack[modelMatrixStackSize - 1], extended.viewProjMatrix));
        }
        else if (modelViewProjInserted) {
#       ifdef LOG_SPECIAL_MATRIX_OPERATIONS
            RT64_LOG_PRINTF("RSP::setVertexCommon(dstIndex %u, dstMax %u): An MVP was inserted and must be inversed.", dstIndex, dstMax);
#       endif

            modelViewProjInserted = false;

            if (!projectionMatrixInversed) {
                invViewProjMatrixStack[projectionMatrixStackSize - 1] = hlslpp::inverse(viewProjMatrixStack[projectionMatrixStackSize - 1]);
                projectionMatrixInversed = true;
            }

            curTransformIndex = static_cast<uint16_t>(worldTransforms.size());
            worldTransforms.emplace_back(hlslpp::mul(hlslpp::mul(modelViewProjMatrix, invViewProjMatrixStack[projectionMatrixStackSize - 1]), extended.viewProjMatrix));
        }

        if (addWorldTransform) {
            uint32_t physicalAddress = modelMatrixPhysicalAddressStack[modelMatrixStackSize - 1];
            workload.physicalAddressTransformMap.emplace(physicalAddress, uint32_t(worldTransformGroups.size()));
            worldTransformGroups.emplace_back(extended.curModelMatrixIdGroupIndex);
            worldTransformSegmentedAddresses.emplace_back(modelMatrixSegmentedAddressStack[modelMatrixStackSize - 1]);
            worldTransformPhysicalAddresses.emplace_back(physicalAddress);
            worldTransformVertexIndices.emplace_back(workload.drawData.vertexCount());

            if (rs64Billboard) {
                workload.drawData.rs64BillboardTransforms.push_back(curTransformIndex);
            }
        }

        // Push a new projection if it's changed.
        if ((projectionIndex < 0) || projectionMatrixChanged || viewportChanged) {
            state->flush();
            addCurrentProjection(getCurrentProjectionType());
        }

        // We push a new set of lights if a vertex actually uses it.
        const GBI *curGBI = state->ext.interpreter->hleGBI;
        uint32_t &geometryMode = geometryModeStack[geometryModeStackSize - 1];
        const bool usesLighting = (geometryMode & G_LIGHTING);
        const bool usesPointLighting = curGBI->flags.pointLighting && (geometryMode & G_POINT_LIGHTING);
        if (usesLighting) {
            if (lightsChanged) {
                auto &rspLights = workload.drawData.rspLights;
                vertexLightIndex = static_cast<uint32_t>(rspLights.size());
                vertexLightCount = lightCount + 1;
                for (int l = 0; l < lightCount + 1; l++) {
                    const Light &light = lights[l];

                    // Decode light into easier to use parameters.
                    interop::RSPLight rspLight;
                    rspLight.col = {
                        light.dir.colr / 255.0f,
                        light.dir.colg / 255.0f,
                        light.dir.colb / 255.0f
                    };

                    rspLight.colc = {
                        light.dir.colcr / 255.0f,
                        light.dir.colcg / 255.0f,
                        light.dir.colcb / 255.0f
                    };

                    if (usesPointLighting && (light.pos.kc > 0)) {
                        rspLight.posDir = {
                            static_cast<float>(light.pos.posx),
                            static_cast<float>(light.pos.posy),
                            static_cast<float>(light.pos.posz)
                        };

                        rspLight.kc = light.pos.kc;
                        rspLight.kl = light.pos.kl;
                        rspLight.kq = light.pos.kq;
                    }
                    else {
                        rspLight.posDir = {
                            static_cast<float>(light.dir.dirx),
                            static_cast<float>(light.dir.diry),
                            static_cast<float>(light.dir.dirz)
                        };

                        rspLight.kc = 0;
                        rspLight.kl = 0;
                        rspLight.kq = 0;
                    }

                    rspLights.push_back(rspLight);
                }

                state->updateDrawStatusAttribute(DrawAttribute::Lights);
                lightsChanged = false;
            }

            curLightIndex = vertexLightIndex;
            curLightCount = vertexLightCount;
        }
        else {
            curLightIndex = 0;
            curLightCount = 0;
        }

        const bool usesFog = (geometryMode & G_FOG);
        if (usesFog) {
            if (fogChanged) {
                auto &rspFogVector = workload.drawData.rspFog;
                vertexFogIndex = static_cast<uint32_t>(rspFogVector.size());
                rspFogVector.emplace_back(fog);
                fogChanged = false;
            }

            // Fog index is encoded as the real index + 1 to use 0 as the "fog disabled" index.
            curFogIndex = vertexFogIndex + 1;
        }
        else {
            curFogIndex = 0;
        }

        const uint32_t textureGenMask = G_LIGHTING | G_TEXTURE_GEN;
        const bool usesTextureGen = (geometryMode & textureGenMask) == textureGenMask;
        if (usesTextureGen) {
            if (lookAtChanged) {
                auto &rspLookAtVector = workload.drawData.rspLookAt;
                vertexLookAtIndex = static_cast<uint32_t>(rspLookAtVector.size());
                rspLookAtVector.emplace_back(lookAt);
                lookAtChanged = false;
            }

            // Look at index is encoded with one bit to determine if texture gen is enabled, another bit 
            // to determine if it's linear texture gen or not, and the rest of the bits to hold the real index.
            curLookAtIndex = RSP_LOOKAT_INDEX_ENABLED;
            curLookAtIndex |= (geometryMode & G_TEXTURE_GEN_LINEAR) ? RSP_LOOKAT_INDEX_LINEAR : 0x0;
            curLookAtIndex |= (vertexLookAtIndex << RSP_LOOKAT_INDEX_SHIFT);
        }
        else {
            curLookAtIndex = 0;
        }

    }

    template<bool addEmptyVelocity, uint32_t vertexSize>
    void RSP::setVertexCommon(uint32_t rdramAddress, uint32_t dstIndex, uint32_t dstMax) {
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        prepareVertexEmit();
        const uint32_t geometryMode = geometryModeStack[geometryModeStackSize - 1];
        const uint32_t textureGenMask = G_LIGHTING | G_TEXTURE_GEN;
        const bool usesTextureGen = (geometryMode & textureGenMask) == textureGenMask;

        auto &posFloats = workload.drawData.posFloats;
        auto &velFloats = workload.drawData.velFloats;
        auto &tcFloats = workload.drawData.tcFloats;
        auto &tcVelFloats = workload.drawData.tcVelFloats;
        auto &normColBytes = workload.drawData.normColBytes;
        auto &viewProjIndices = workload.drawData.viewProjIndices;
        auto &worldIndices = workload.drawData.worldIndices;
        auto &fogIndices = workload.drawData.fogIndices;
        auto &lightIndices = workload.drawData.lightIndices;
        auto &lightCounts = workload.drawData.lightCounts;
        auto &lookAtIndices = workload.drawData.lookAtIndices;
        auto &posTransformed = workload.drawData.posTransformed;
        auto &posScreen = workload.drawData.posScreen;
        const auto &mvp = modelViewProjMatrix;
        const uint32_t n = dstMax - dstIndex;
        const uint32_t globalIndex = workload.drawData.vertexCount();
        const uint32_t newCount = globalIndex + n;
        // One resize per vector for the whole batch, then indexed stores (was ~21 emplace_backs per vertex).
        posFloats.resize(size_t(newCount) * 3);
        normColBytes.resize(size_t(newCount) * 4);
        viewProjIndices.resize(newCount);
        worldIndices.resize(newCount);
        fogIndices.resize(newCount);
        lightIndices.resize(newCount);
        lightCounts.resize(newCount);
        lookAtIndices.resize(newCount);
        posTransformed.resize(newCount);
        posScreen.resize(newCount);
        if constexpr (addEmptyVelocity) {
            velFloats.resize(size_t(newCount) * 3);
            tcVelFloats.resize(size_t(newCount) * 2);
        }
        for (uint32_t k = 0; k < n; k++) {
            const uint32_t i = dstIndex + k;
            const uint32_t gi = globalIndex + k;
            auto &v = vertices[i];
            posFloats[gi * 3 + 0] = v.x;
            posFloats[gi * 3 + 1] = v.y;
            posFloats[gi * 3 + 2] = v.z;
            normColBytes[gi * 4 + 0] = v.color.r;
            normColBytes[gi * 4 + 1] = v.color.g;
            normColBytes[gi * 4 + 2] = v.color.b;
            normColBytes[gi * 4 + 3] = v.color.a;
            viewProjIndices[gi] = curViewProjIndex;
            worldIndices[gi] = curTransformIndex;
            fogIndices[gi] = curFogIndex;
            lightIndices[gi] = curLightIndex;
            lightCounts[gi] = curLightCount;
            lookAtIndices[gi] = curLookAtIndex;
            indices[i] = gi;
            used[i] = false;

            if constexpr (addEmptyVelocity) {
                velFloats[gi * 3 + 0] = 0.0f;
                velFloats[gi * 3 + 1] = 0.0f;
                velFloats[gi * 3 + 2] = 0.0f;
                tcVelFloats[gi * 2 + 0] = 0.0f;
                tcVelFloats[gi * 2 + 1] = 0.0f;
            }
        }

        readExtendedVertexSegment<3, vertexSize>(rdramAddress, dstIndex, dstMax, globalIndex, G_EX_VERTEX_POSITION, posFloats);
        readExtendedVertexSegment<3, vertexSize>(rdramAddress, dstIndex, dstMax, globalIndex, G_EX_VERTEX_VELOCITY, velFloats);

        const interop::RSPViewport &viewport = viewportStack[viewportStackSize - 1];
        for (uint32_t k = 0; k < n; k++) {
            const uint32_t gi = globalIndex + k;
            const hlslpp::float4 tfPos = hlslpp::mul(hlslpp::float4(posFloats[gi * 3 + 0], posFloats[gi * 3 + 1], posFloats[gi * 3 + 2], 1.0f), mvp);
            posTransformed[gi] = tfPos;
            const hlslpp::float3 ps = (tfPos.xyz / hlslpp::float3(tfPos.w, -tfPos.w, tfPos.w)) * viewport.scale + viewport.translate;
            posScreen[gi] = ps;
        }

        tcFloats.resize(size_t(newCount) * 2);
        if (usesTextureGen) {
            const float TextureSc = static_cast<float>(textureState.sc);
            const float TextureTc = static_cast<float>(textureState.tc);
            for (uint32_t k = 0; k < n; k++) {
                const uint32_t gi = globalIndex + k;
                tcFloats[gi * 2 + 0] = TextureSc;
                tcFloats[gi * 2 + 1] = TextureTc;
            }
        }
        else {
            const int32_t TextureSc = (int32_t)(textureState.sc);
            const int32_t TextureTc = (int32_t)(textureState.tc);
            const double Divisor = 65536.0f * 32.0f;
            for (uint32_t k = 0; k < n; k++) {
                const uint32_t i = dstIndex + k;
                const uint32_t gi = globalIndex + k;
                tcFloats[gi * 2 + 0] = (float)((double)((vertices[i].s) * TextureSc) / Divisor);
                tcFloats[gi * 2 + 1] = (float)((double)((vertices[i].t) * TextureTc) / Divisor);
            }
        }
    }

    uint32_t RSP::appendClippedVertex(uint32_t ga, uint32_t gb, float t) {
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        auto &posFloats = workload.drawData.posFloats;
        auto &velFloats = workload.drawData.velFloats;
        auto &tcFloats = workload.drawData.tcFloats;
        auto &tcVelFloats = workload.drawData.tcVelFloats;
        auto &normColBytes = workload.drawData.normColBytes;
        auto &viewProjIndices = workload.drawData.viewProjIndices;
        auto &worldIndices = workload.drawData.worldIndices;
        auto &fogIndices = workload.drawData.fogIndices;
        auto &lightIndices = workload.drawData.lightIndices;
        auto &lightCounts = workload.drawData.lightCounts;
        auto &lookAtIndices = workload.drawData.lookAtIndices;
        auto &posTransformed = workload.drawData.posTransformed;
        auto &posScreen = workload.drawData.posScreen;

        const uint32_t newIndex = workload.drawData.vertexCount();
        auto lf = [t](float a, float b) { return a + (b - a) * t; };

        for (int k = 0; k < 3; k++) posFloats.emplace_back(lf(posFloats[ga * 3 + k], posFloats[gb * 3 + k]));
        for (int k = 0; k < 3; k++) velFloats.emplace_back(lf(velFloats[ga * 3 + k], velFloats[gb * 3 + k]));
        for (int k = 0; k < 2; k++) tcFloats.emplace_back(lf(tcFloats[ga * 2 + k], tcFloats[gb * 2 + k]));
        for (int k = 0; k < 2; k++) tcVelFloats.emplace_back(lf(tcVelFloats[ga * 2 + k], tcVelFloats[gb * 2 + k]));
        for (int k = 0; k < 4; k++) {
            float c = lf((float)normColBytes[ga * 4 + k], (float)normColBytes[gb * 4 + k]);
            int ci = (int)(c + 0.5f);
            normColBytes.emplace_back((uint8_t)(ci < 0 ? 0 : (ci > 255 ? 255 : ci)));
        }
        // Both endpoints of an F5 tri come from one setVertex batch, so they share the same
        // transform/light/fog indices; copy them from ga (they equal gb's).
        viewProjIndices.emplace_back(viewProjIndices[ga]);
        worldIndices.emplace_back(worldIndices[ga]);
        fogIndices.emplace_back(fogIndices[ga]);
        lightIndices.emplace_back(lightIndices[ga]);
        lightCounts.emplace_back(lightCounts[ga]);
        lookAtIndices.emplace_back(lookAtIndices[ga]);

        // Clip-space lerp equals the model-space lerp's transform (MVP affine); posScreen from it.
        const hlslpp::float4 pt = posTransformed[ga] + (posTransformed[gb] - posTransformed[ga]) * t;
        posTransformed.emplace_back(pt);
        const interop::RSPViewport &viewport = viewportStack[viewportStackSize - 1];
        const hlslpp::float3 ps = (pt.xyz / hlslpp::float3(pt.w, -pt.w, pt.w)) * viewport.scale + viewport.translate;
        posScreen.emplace_back(ps);
        return newIndex;
    }

    void RSP::modifyVertex(uint16_t dstIndex, uint16_t dstAttribute, uint32_t value) {
        if (dstIndex >= RSP_MAX_VERTICES) {
            assert(false && "Vertex index is not valid. DL is possibly corrupted.");
            return;
        }

        // If the vertex was used already in the frame, then we create a new copy instead.
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        auto &normColBytes = workload.drawData.normColBytes;
        auto &tcFloats = workload.drawData.tcFloats;
        auto &tcVelFloats = workload.drawData.tcVelFloats;
        auto &fogIndices = workload.drawData.fogIndices;
        auto &lightIndices = workload.drawData.lightIndices;
        auto &lightCounts = workload.drawData.lightCounts;
        auto &lookAtIndices = workload.drawData.lookAtIndices;
        auto &modifyPosUints = workload.drawData.modifyPosUints;
        auto &posScreen = workload.drawData.posScreen;
        uint32_t globalIndex = indices[dstIndex];
        if (used[dstIndex]) {
            auto &posFloats = workload.drawData.posFloats;
            auto &velFloats = workload.drawData.velFloats;
            auto &viewProjIndices = workload.drawData.viewProjIndices;
            auto &worldIndices = workload.drawData.worldIndices;
            auto &posTransformed = workload.drawData.posTransformed;
            const uint32_t newIndex = workload.drawData.vertexCount();
            posFloats.emplace_back(posFloats[globalIndex * 3 + 0]);
            posFloats.emplace_back(posFloats[globalIndex * 3 + 1]);
            posFloats.emplace_back(posFloats[globalIndex * 3 + 2]);
            velFloats.emplace_back(velFloats[globalIndex * 3 + 0]);
            velFloats.emplace_back(velFloats[globalIndex * 3 + 1]);
            velFloats.emplace_back(velFloats[globalIndex * 3 + 2]);
            normColBytes.emplace_back(normColBytes[globalIndex * 4 + 0]);
            normColBytes.emplace_back(normColBytes[globalIndex * 4 + 1]);
            normColBytes.emplace_back(normColBytes[globalIndex * 4 + 2]);
            normColBytes.emplace_back(normColBytes[globalIndex * 4 + 3]);
            tcFloats.emplace_back(tcFloats[globalIndex * 2 + 0]);
            tcFloats.emplace_back(tcFloats[globalIndex * 2 + 1]);
            tcVelFloats.emplace_back(tcVelFloats[globalIndex * 2 + 0]);
            tcVelFloats.emplace_back(tcVelFloats[globalIndex * 2 + 1]);
            viewProjIndices.emplace_back(viewProjIndices[globalIndex]);
            worldIndices.emplace_back(worldIndices[globalIndex]);
            fogIndices.emplace_back(fogIndices[globalIndex]);
            lightIndices.emplace_back(lightIndices[globalIndex]);
            lightCounts.emplace_back(lightCounts[globalIndex]);
            lookAtIndices.emplace_back(lookAtIndices[globalIndex]);
            posTransformed.emplace_back(posTransformed[globalIndex]);
            posScreen.emplace_back(posScreen[globalIndex]);
            indices[dstIndex] = newIndex;
            used[dstIndex] = false;
            globalIndex = indices[dstIndex];
        }

        // Modify the attributes.
        switch (dstAttribute) {
        case G_MWO_POINT_RGBA: {
            normColBytes[globalIndex * 4 + 0] = (value >> 24) & 0xFF;
            normColBytes[globalIndex * 4 + 1] = (value >> 16) & 0xFF;
            normColBytes[globalIndex * 4 + 2] = (value >> 8) & 0xFF;
            normColBytes[globalIndex * 4 + 3] = value & 0xFF;
            fogIndices[globalIndex] = 0;
            lightIndices[globalIndex] = 0;
            lightCounts[globalIndex] = 0;
            break;
        }
        case G_MWO_POINT_ST: {
            const float s = int16_t((value >> 16) & 0xFFFF) / 32.0f;
            const float t = int16_t(value & 0xFFFF) / 32.0f;
            tcFloats[globalIndex * 2 + 0] = s;
            tcFloats[globalIndex * 2 + 1] = t;
            lookAtIndices[globalIndex] = 0;
            break;
        }
        case G_MWO_POINT_XYSCREEN: {
            // First bit being 0 indicates it should modify only XY.
            modifyPosUints.emplace_back(globalIndex << 1);
            modifyPosUints.emplace_back(value);

            // We decode on the CPU anyway for draw area tracking and the debugger.
            const uint16_t extX = (value >> 16) & 0xFFFF;
            const uint16_t extY = value & 0xFFFF;
            posScreen[globalIndex][0] = int16_t(extX) / 4.0f;
            posScreen[globalIndex][1] = int16_t(extY) / 4.0f;
            break;
        }
        case G_MWO_POINT_ZSCREEN: {
            // First bit being 1 indicates it should modify only Z.
            modifyPosUints.emplace_back((globalIndex << 1) | 0x1);
            modifyPosUints.emplace_back(value);

            // We decode on the CPU anyway for depth tracking, branchZ and the debugger.
            posScreen[globalIndex][2] = value / 65536.0f;
            break;
        }
        default:
            assert(false && "Unsupported modify vertex");
            break;
        }
    }
    
    void RSP::branchZ(uint32_t branchDl, uint16_t vtxIndex, uint32_t zValue, DisplayList **dl) {
        const bool forceBranch = state->ext.enhancementConfig->f3dex.forceBranch || extended.forceBranch;
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        const Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        const uint32_t globalIndex = indices[vtxIndex];
        const float screenZ = workload.drawData.posScreen[globalIndex][2] * DepthRange;
        const float zValueFloat = zValue / 65536.0f;
        if (forceBranch || (screenZ < zValueFloat)) {
            const uint32_t rdramAddress = fromSegmentedMasked(branchDl);
            *dl = reinterpret_cast<DisplayList *>(state->fromRDRAM(rdramAddress)) - 1;
        }
    }

    void RSP::branchW(uint32_t branchDl, uint16_t vtxIndex, uint32_t wValue, DisplayList **dl) {
        const bool forceBranch = state->ext.enhancementConfig->f3dex.forceBranch || extended.forceBranch;
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        const Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        const uint32_t globalIndex = indices[vtxIndex];
        const float posW = workload.drawData.posTransformed[globalIndex][3];
        if (forceBranch || (posW < static_cast<float>(wValue))) {
            const uint32_t rdramAddress = fromSegmentedMasked(branchDl);
            *dl = reinterpret_cast<DisplayList *>(state->fromRDRAM(rdramAddress)) - 1;
        }
    }

    void RSP::setGeometryMode(uint32_t mask) {
        geometryModeStack[geometryModeStackSize - 1] |= mask;
        state->updateDrawStatusAttribute(DrawAttribute::GeometryMode);
    }

    void RSP::pushGeometryMode() {
        if (geometryModeStackSize < RSP_EXTENDED_STACK_SIZE) {
            geometryModeStack[geometryModeStackSize] = geometryModeStack[geometryModeStackSize - 1];
            geometryModeStackSize++;
        }
    }

    void RSP::popGeometryMode() {
        if (geometryModeStackSize > 1) {
            geometryModeStackSize--;
            state->updateDrawStatusAttribute(DrawAttribute::GeometryMode);
        }
    }

    void RSP::clearGeometryMode(uint32_t mask) {
        geometryModeStack[geometryModeStackSize - 1] &= ~mask;
        state->updateDrawStatusAttribute(DrawAttribute::GeometryMode);
    }

    void RSP::modifyGeometryMode(uint32_t offMask, uint32_t onMask) {
        uint32_t &geometryMode = geometryModeStack[geometryModeStackSize - 1];
        geometryMode &= offMask;
        geometryMode |= onMask;
        state->updateDrawStatusAttribute(DrawAttribute::GeometryMode);
    }

    void RSP::setObjRenderMode(uint32_t value) {
        objRenderMode = value;
        state->updateDrawStatusAttribute(DrawAttribute::ObjRenderMode);
    }

    void RSP::setViewport(uint32_t address) {
        setViewport(address, extended.global.viewportOrigin, extended.global.viewportOffsetX, extended.global.viewportOffsetY);
    }
    
    void RSP::setViewport(uint32_t address, uint16_t ori, int16_t offx, int16_t offy) {
        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const Vp_t *vp = reinterpret_cast<const Vp_t *>(state->fromRDRAM(rdramAddress));
        interop::RSPViewport &viewport = viewportStack[viewportStackSize - 1];
        viewport.scale.x = float(vp->vscale[1]) / 4.0f;
        viewport.scale.y = float(vp->vscale[0]) / 4.0f;
        viewport.scale.z = float(vp->vscale[3]) / DepthRange;
        viewport.translate.x = float(state->rdp->movedFromOrigin(vp->vtrans[1], ori) + offx) / 4.0f;
        viewport.translate.y = float(vp->vtrans[0] + offy) / 4.0f;
        viewport.translate.z = float(vp->vtrans[3]) / DepthRange;
        extended.viewportOriginStack[viewportStackSize - 1] = ori;
        viewportChanged = true;
    }

    void RSP::pushViewport() {
        if (viewportStackSize < RSP_EXTENDED_STACK_SIZE) {
            viewportStack[viewportStackSize] = viewportStack[viewportStackSize - 1];
            extended.viewportOriginStack[viewportStackSize] = extended.viewportOriginStack[viewportStackSize - 1];
            viewportStackSize++;
        }
    }

    void RSP::popViewport() {
        if (viewportStackSize > 1) {
            viewportStackSize--;
            viewportChanged = true;
        }
    }
    
    void RSP::setLight(uint8_t index, uint32_t address) {
        assert((index >= 0) && (index <= RSP_MAX_LIGHTS));
        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const uint8_t *data = reinterpret_cast<const uint8_t *>(state->fromRDRAM(rdramAddress));
        memcpy(&lights[index], data, sizeof(Light));
        lightsChanged = true;
    }

    void RSP::setLightColor(uint8_t index, uint32_t value) {
        assert((index >= 0) && (index <= RSP_MAX_LIGHTS));
        auto &rawLight = lights[index].raw;
        rawLight.words[0] = value;
        rawLight.words[1] = value;
        lightsChanged = true;
    }

    void RSP::setLightCount(uint8_t count) {
        lightCount = count;
        lightsChanged = true;
    }

    void RSP::setClipRatioEdge(uint8_t index, int16_t value) {
        assert(index < clipRatios.size());
        clipRatios[index] = value;
        viewportChanged = true;
    }

    void RSP::setClipRatioAll(int16_t value) {
        setClipRatioEdge(0, value);
        setClipRatioEdge(1, value);
        setClipRatioEdge(2, -value);
        setClipRatioEdge(3, -value);
    }

    void RSP::setPerspNorm(uint32_t perspNorm) {
        // TODO
    }

    void RSP::setLookAt(uint8_t index, uint32_t address) {
        assert(index < 2);
        const uint32_t rdramAddress = fromSegmentedMasked(address);
        const DirLight *dirLight = reinterpret_cast<const DirLight *>(state->fromRDRAM(rdramAddress));
        auto &dstLookAt = (index == 1) ? lookAt.y : lookAt.x;
        if ((dirLight->dirx != 0) || (dirLight->diry != 0) || (dirLight->dirz != 0)) {
            dstLookAt = hlslpp::normalize(hlslpp::float3(float(dirLight->dirx), float(dirLight->diry), float(dirLight->dirz)));
        }
        else {
            dstLookAt = { 0.0f, 0.0f, 0.0f };
        }

        lookAtChanged = true;
    }

    void RSP::setLookAtVectors(interop::float3 x, interop::float3 y) {
        lookAt.x = x;
        lookAt.y = y;
        lookAtChanged = true;
    }

    void RSP::setFog(int16_t mul, int16_t offset) {
        fog.mul = mul;
        fog.offset = offset;
        fogChanged = true;
    }
    
    void RSP::setTexture(uint8_t tile, uint8_t level, uint8_t on, uint16_t sc, uint16_t tc) {
        textureState.tile = tile;
        textureState.levels = level + 1;
        textureState.on = on;
        textureState.sc = sc;
        textureState.tc = tc;
    }

    void RSP::setOtherMode(uint32_t high, uint32_t low) {
        interop::OtherMode &otherMode = otherModeStack[otherModeStackSize - 1];
        otherMode.H = high;
        otherMode.L = low;
        state->rdp->setOtherMode(otherMode.H, otherMode.L);
    }

    void RSP::pushOtherMode() {
        if (otherModeStackSize < RSP_EXTENDED_STACK_SIZE) {
            otherModeStack[otherModeStackSize] = otherModeStack[otherModeStackSize - 1];
            otherModeStackSize++;
        }
    }

    void RSP::popOtherMode() {
        if (otherModeStackSize > 1) {
            otherModeStackSize--;
            const interop::OtherMode &otherMode = otherModeStack[otherModeStackSize - 1];
            state->rdp->setOtherMode(otherMode.H, otherMode.L);
        }
    }

    void RSP::setOtherModeL(uint32_t size, uint32_t off, uint32_t data) {
        interop::OtherMode &otherMode = otherModeStack[otherModeStackSize - 1];
        const uint32_t mask = (((uint64_t)(1) << size) - 1) << off;
        otherMode.L = (otherMode.L & (~mask)) | data;
        state->rdp->setOtherMode(otherMode.H, otherMode.L);
    }

    void RSP::setOtherModeH(uint32_t size, uint32_t off, uint32_t data) {
        interop::OtherMode &otherMode = otherModeStack[otherModeStackSize - 1];
        const uint32_t mask = (((uint64_t)(1) << size) - 1) << off;
        otherMode.H = (otherMode.H & (~mask)) | data;
        state->rdp->setOtherMode(otherMode.H, otherMode.L);
    }

    void RSP::setColorImage(uint8_t fmt, uint8_t siz, uint16_t width, uint32_t segAddress) {
        state->rdp->setColorImage(fmt, siz, width, fromSegmented(segAddress));
    }

    void RSP::setDepthImage(uint32_t segAddress) {
        state->rdp->setDepthImage(fromSegmented(segAddress));
    }

    void RSP::setTextureImage(uint8_t fmt, uint8_t siz, uint16_t width, uint32_t segAddress) {
        state->rdp->setTextureImage(fmt, siz, width, fromSegmented(segAddress));
    }

    // VR: the game's far distance as a plane facing the triangle, so every direction gets the same reach; false when the whole triangle lies past it.
    struct RS64VrFarPlane {
        bool active = false;
        hlslpp::float4x4 inv;
        hlslpp::float3 n = hlslpp::float3(0.0f, 0.0f, 1.0f);
        float d = 0.0f;
    };

    static bool rs64VrFarPlane(const hlslpp::float4x4 &P, const std::vector<hlslpp::float4> &posTransformed, const uint32_t globalIndices[3], float farDepth, RS64VrFarPlane &plane) {
        static hlslpp::float4x4 s_proj;
        static hlslpp::float4x4 s_inv;
        static bool s_haveInv = false;

        if (!s_haveInv || (std::memcmp(&P, &s_proj, sizeof(P)) != 0)) {
            s_proj = P;
            s_inv = hlslpp::inverse(P);
            s_haveInv = true;
        }

        const float denom = float(P[2][2]) - farDepth * float(P[2][3]);
        const float zFar = (std::fabs(denom) > 1e-12f) ? (farDepth * float(P[3][3]) - float(P[3][2])) / denom : 0.0f;

        if (std::isfinite(zFar) && (std::fabs(zFar) > 0.0f)) {
            hlslpp::float3 cam[3];
            hlslpp::float3 centre(0.0f, 0.0f, 0.0f);

            for (int i = 0; i < 3; i++) {
                cam[i] = hlslpp::mul(posTransformed[globalIndices[i]], s_inv).xyz;
                centre += cam[i] / 3.0f;
            }

            const float len = float(hlslpp::length(centre));

            if (len > 1e-6f) {
                // The flat far plane reaches zFar / cos from straight ahead, so a sphere at zFar cut the view's outer part in a circle (explosions in
                // the boot logos); inside the flat view the reach is the plane's, outside it the reach at the view's corners.
                const float tanX = (std::fabs(float(P[0][0])) > 1e-6f) ? 1.0f / std::fabs(float(P[0][0])) : 1.0f;
                const float tanY = (std::fabs(float(P[1][1])) > 1e-6f) ? 1.0f / std::fabs(float(P[1][1])) : 1.0f;
                const float cosCorner = 1.0f / std::sqrt(1.0f + tanX * tanX + tanY * tanY);

                plane.n = centre / len;
                plane.d = std::fabs(zFar) / std::max(std::fabs(float(plane.n.z)), cosCorner);
                plane.inv = s_inv;

                int beyond = 0;

                for (int i = 0; i < 3; i++) {
                    if (float(hlslpp::dot(cam[i], plane.n)) > plane.d) {
                        beyond++;
                    }
                }

                if (beyond == 3) {
                    return false;
                }

                plane.active = (beyond > 0);
            }
        }

        return true;
    }

    // Full-frustum CPU clipping (default on; ROGUESQ_F5_NO_NEAR_CLIP=1 disables). RS64's skybox dome
    // is a small mesh scaled ~25x and wrapped around the camera, so its triangles are gigantic in clip
    // space (NDC coords in the tens-to-hundreds) and/or cross the near plane (w<=0). Hardware's RSP
    // clips every triangle to the view frustum before the RDP rasterizes; RT64 hands the GPU the whole
    // triangle, and coordinates that large overflow the rasterizer guard band -> the triangle is
    // dropped -> black sky. Fix: Sutherland-Hodgman clip in clip space against the near plane and the
    // four lateral frustum planes (-w<=x<=w, -w<=y<=w), appending model-space-lerped verts (the GPU CS
    // re-transform reproduces the exact clipped position because MVP is affine). Triggered only for
    // triangles that actually leave the guard band (any vertex w<=near, or |x|,|y| > kGuard*w), so
    // normal on-screen geometry keeps its exact prior path and the GPU guard band handles mild
    // edge-straddling. The far plane z <= w is clipped too, as the F5 ucode does (trivial reject + clipper overlay);
    // the GPU's own depth clip sits at ndc 513/511 with the 1/1024 depth mapping, so geometry past the far plane survived. ROGUESQ_F5_FAR_CLIP=0 disables.
#ifdef __SWITCH__
    // ROGUESQ_LOG_WALK_PROFILE: split of the per-triangle drawIndexedTri cost (setup, clipTriangle, rest) in nanoseconds.
    // Only the averaged sums are printed, so per-call clock granularity does not matter. (Reading the ARM generic counter
    // from user mode traps on Switch, so use the standard monotonic clock.)
    static uint64_t g_ri_total = 0, g_ri_pre = 0, g_ri_clip = 0, g_ri_post = 0, g_ri_n = 0, g_ri_drop = 0, g_ri_extreme = 0;
    static inline uint64_t ri_ticks() {
        return (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    // ROGUESQ_LOG_RIPROF=1: per-triangle timing; off by default because the clock reads cost CPU time.
    static inline bool ri_prof_on() {
        static const bool on = rs64env::on("ROGUESQ_LOG_RIPROF");
        return on;
    }
    // One-time calibration of the clock call cost, so the per-triangle numbers can be read without the timer overhead.
    static double ri_clock_ns() {
        static double s_ns = -1.0;
        if (s_ns < 0.0) {
            volatile uint64_t sink = 0;
            const uint64_t c0 = ri_ticks();
            for (int k = 0; k < 500; k++) sink = ri_ticks();
            const uint64_t c1 = ri_ticks();
            (void)sink;
            s_ns = double(c1 - c0) / 500.0;
        }
        return s_ns;
    }
#endif
    bool RSP::clipTriangle(Workload &workload, FramebufferPair &fbPair, const uint32_t globalIndices[3], uint32_t geometryMode, bool doubleSided, uint32_t cullTestMask) {
        auto &drawCall = state->drawCall;
        auto &minMatrix = drawCall.minWorldMatrix;
        auto &maxMatrix = drawCall.maxWorldMatrix;
        constexpr float kNearW = 1e-4f;
        constexpr float kGuard = 2.0f;   // clip only when a vertex leaves this NDC band (GPU guard band is larger)
        // The x band follows the widescreen widening, or an ultrawide view (32:9 is ~2.5x) cuts the sky dome inside the screen.
        const hlslpp::float2 resScale = state->ext.sharedQueueResources->resolutionScale;
        const float widen = (float(resScale.y) > 0.0f) ? float(resScale.x) / float(resScale.y) : 1.0f;
        const float guardX = std::max(kGuard, 1.25f * widen);
        const bool degenerate = (globalIndices[0] == globalIndices[1]) || (globalIndices[1] == globalIndices[2]) || (globalIndices[0] == globalIndices[2]);
        static int s_clip = -1;
        if (s_clip < 0) { s_clip = rs64env::on("ROGUESQ_F5_NO_NEAR_CLIP") ? 0 : 1; }

        static const bool s_farClip = rs64env::on("ROGUESQ_F5_FAR_CLIP", true);
        bool extreme = false;
        bool anyNear = false;
        int farCount = 0;
        const float farDepth = ((farClipGeomMode != 0) && (geometryMode == farClipGeomMode)) ? std::min(farClipDepth, farClipGeomDepth) : farClipDepth;

        // The near plane is a quarter of the game's near distance (w at the projection's z = -w), so flying between Corellia's buildings no longer cuts
        // them open. Depth past the game's near plane stays inside the 1/1024 depth mapping, so it still sorts. An orthographic projection keeps z = -w.
        constexpr float kNearFraction = 0.25f;
        const hlslpp::float4x4 &proj = projMatrixStack[projectionMatrixStackSize - 1];
        const float nzw = float(proj[2][2]) + float(proj[2][3]);
        const float nearEye = (nzw != 0.0f) ? -(float(proj[3][2]) + float(proj[3][3])) / nzw : 0.0f;
        const float gameNearW = nearEye * float(proj[2][3]) + float(proj[3][3]);
        const bool perspective = (float(proj[3][3]) == 0.0f) && (gameNearW > kNearW);
        const float nearW = perspective ? std::max(kNearW, kNearFraction * gameNearW) : kNearW;
        // VR draws each eye with its own projection after recording, so near and side clips against the game camera would cut what the head turns to; the GPU clips per eye.
        // The game's far distance still cuts geometry (Taloraan's cloud layers), on a plane facing each triangle so every direction gets the same reach.
        // Camera space is clip space times the inverse projection (affine for these points, w stays 1).
        const bool vr = rs64_vr_active() != 0;
        RS64VrFarPlane vrFarPlane;

        // The crawl's starfield sits at the far distance (and further once VR pushes it back), so the crawl keeps it all.
        if (s_clip && !degenerate && vr && s_farClip && (rs64_crawl_playing() == 0)) {
            if (!rs64VrFarPlane(viewProjMatrixStack[projectionMatrixStackSize - 1], workload.drawData.posTransformed, globalIndices, farDepth, vrFarPlane)) {
                return true;
            }
        }

        if (s_clip && !degenerate && !vr) {
            for (int i = 0; i < 3; i++) {
                const hlslpp::float4 p = workload.drawData.posTransformed[globalIndices[i]];
                const float pw = p.w, px = p.x, py = p.y;
                if (s_farClip && p.z > farDepth * pw) farCount++;

                // A point between the camera and the near plane has a tiny w and, with the GPU's depth clamp on, was thrown across the screen as a one-frame streak.
                const float pz = p.z;
                const bool nearOut = perspective ? (pw < nearW) : ((pw <= kNearW) || (pz + pw < 0.0f));
                if (nearOut) { extreme = true; anyNear = true; }
                const float apx = px < 0.0f ? -px : px;
                const float apy = py < 0.0f ? -py : py;
                if (apx > guardX * pw || apy > kGuard * pw) extreme = true;
            }
        }

        if (farCount == 3) return true;
        if (farCount > 0) extreme = true;

        if (vrFarPlane.active) {
            extreme = true;
            farCount = 1;
        }
        // The skybox dome (the only cull=BOTH geometry) is pinned to a flat far-plane primDepth in
        // State::loadDrawState. Its back hemisphere (101 of 149 tris sit behind the camera) would then
        // draw its near-plane cap at the far plane. The front hemisphere alone covers the whole view,
        // so drop any dome tri that touches the near plane, matching the RSP's hardware near-clip.
        // Only the game-pinned sky (zSource=PRIM) is flattened; other cull=BOTH geometry keeps real depth.
        const bool isDomeTri = cullBothMask != 0 && (geometryMode & cullBothMask) == cullBothMask &&
                               (state->rdp->otherMode.L & G_ZS_PRIM) != 0;
        // ROGUESQ_F5_DOME_NEAR_DROP=0 near-clips these tris instead of dropping them.
        static const bool s_domeNearDrop = rs64env::on("ROGUESQ_F5_DOME_NEAR_DROP", true);
        if (anyNear && isDomeTri && s_domeNearDrop) return true;

#ifdef __SWITCH__
        if (extreme) g_ri_extreme++;
#endif
        if (extreme) {
            // Signed distance to near and the guard-band lateral planes; clipping at |x| = w cut the sky at the 4:3 edge once widescreen widens the view.
            auto planeDist = [guardX, farDepth, perspective, nearW, &vrFarPlane](const hlslpp::float4 &p, int plane) -> float {
                const float x = p.x, y = p.y, z = p.z, w = p.w;
                switch (plane) {
                    case 0:  return perspective ? (w - nearW) : std::min(w - kNearW, z + w);
                    case 1:  return guardX * w + x;
                    case 2:  return guardX * w - x;
                    case 3:  return kGuard * w + y;
                    case 4:  return kGuard * w - y;
                    case 6:  return vrFarPlane.d - float(hlslpp::dot(hlslpp::mul(p, vrFarPlane.inv).xyz, vrFarPlane.n));
                    default: return farDepth * w - z;
                }
            };
            uint32_t poly[12];
            poly[0] = globalIndices[0]; poly[1] = globalIndices[1]; poly[2] = globalIndices[2];
            int polyN = 3;
            const int planeFirst = vrFarPlane.active ? 6 : 0;
            const int planeCount = vrFarPlane.active ? 7 : ((farCount > 0) ? 6 : 5);
            // A cloud sheet cut at the far plane fades out to it (its alpha is texture times vertex alpha): a hard cut drew a straight edge across the
            // nearest layers when flying close to them.
            const bool sheetFade = (farClipGeomMode != 0) && (geometryMode == farClipGeomMode);
            for (int pl = planeFirst; pl < planeCount && polyN > 0; pl++) {
                uint32_t out[12];
                int outCnt = 0;
                for (int i = 0; i < polyN; i++) {
                    const uint32_t gA = poly[i];
                    const uint32_t gB = poly[(i + 1) % polyN];
                    const float dA = planeDist(workload.drawData.posTransformed[gA], pl);
                    const float dB = planeDist(workload.drawData.posTransformed[gB], pl);
                    const bool inA = dA >= 0.0f;
                    const bool inB = dB >= 0.0f;
                    if (inA && outCnt < 12) out[outCnt++] = gA;
                    if ((inA != inB) && outCnt < 12) {
                        const float t = dA / (dA - dB);
                        const uint32_t cut = appendClippedVertex(gA, gB, t);

                        if (sheetFade && (pl == 5)) {
                            workload.drawData.normColBytes[cut * 4 + 3] = 0;
                        }

                        out[outCnt++] = cut;
                    }
                }
                polyN = outCnt;
                for (int i = 0; i < polyN; i++) poly[i] = out[i];
            }
            // appendClippedVertex reallocated the drawData vectors; access them fresh (the outer
            // faceIndices/worldIndices/posScreen/tcFloats references may now dangle).
            auto &fFaceIndices = workload.drawData.faceIndices;
            auto &fWorldIndices = workload.drawData.worldIndices;
            auto &fPosScreen = workload.drawData.posScreen;
            auto &fTcFloats = workload.drawData.tcFloats;

            // While RT shadows are on, a triangle wholly outside the view (behind the camera, off to a side) is kept for the shadow casters only. It is never
            // drawn: unclipped, its behind-the-camera vertices smear across the screen edge (interpolated frames rebuild them from screen space). ROGUESQ_RT_SHADOWS_OFFSCREEN=0 drops it.
            static const bool s_castOffscreen = rs64lights::envFloat("ROGUESQ_RT_SHADOWS_OFFSCREEN", 1.0f) != 0.0f;

            // The boot logo sequence (level 19, gCurrentLevel u32 at 0x80130B70) stages its next logo out of view, so nothing off screen casts there.
            constexpr uint32_t kCurrentLevelPhys = 0x130B70u;
            constexpr uint32_t kBootLogoLevel = 19u;
            const bool bootIntro = (state->RDRAM != nullptr) && (*reinterpret_cast<const uint32_t *>(state->RDRAM + kCurrentLevelPhys) == kBootLogoLevel);
            // A triangle clipped at the near plane or the guard band casts whole too: a huge close object (a World Devastator) otherwise cast only its
            // on-screen pieces, and its shadow came out cut into bands.
            const bool castWhole = s_castOffscreen && !bootIntro && (farCount == 0) && !isDomeTri && rs64lights::config().shadows.load(std::memory_order_relaxed);
            if (castWhole) {
                const interop::OtherMode &om = otherModeStack[otherModeStackSize - 1];
                workload.rs64CastOnly.push_back({ { globalIndices[0], globalIndices[1], globalIndices[2] }, om.L, om.H, fWorldIndices[globalIndices[0]], workload.drawData.viewProjIndices[globalIndices[0]] });
            }

            if (polyN < 3) {
                return true;
            }
            const bool usesCulling = !doubleSided && (geometryMode & cullTestMask);
            const FixedRect &scissorRect = state->rdp->scissorRectStack[state->rdp->scissorStackSize - 1];
            for (int f = 1; f + 1 < polyN; f++) {
                const uint32_t gg[3] = { poly[0], poly[f], poly[f + 1] };
                for (int i = 0; i < 3; i++) {
                    state->rdp->updateCallTexcoords(fTcFloats[gg[i] * 2 + 0], fTcFloats[gg[i] * 2 + 1]);
                    fFaceIndices.push_back(gg[i]);
                    minMatrix = std::min(minMatrix, fWorldIndices[gg[i]]);
                    maxMatrix = std::max(maxMatrix, fWorldIndices[gg[i]]);
                }
                bool visibleTri = true;
                if (usesCulling) {
                    const hlslpp::float3 U = fPosScreen[gg[1]] - fPosScreen[gg[0]];
                    const hlslpp::float3 V = fPosScreen[gg[2]] - fPosScreen[gg[0]];
                    const hlslpp::float3 N = hlslpp::cross(V, U);
                    visibleTri = (N.z >= 0.0f);
                }
                if (visibleTri && !scissorRect.isNull()) {
                    fbPair.scissorRect.merge(scissorRect);
                    FixedRect drawRect;
                    for (int i = 0; i < 3; i++) {
                        const hlslpp::float3 &v = fPosScreen[gg[i]];
                        drawRect.ulx = std::min(drawRect.ulx, int32_t(v[0] * 4.0f));
                        drawRect.uly = std::min(drawRect.uly, int32_t(v[1] * 4.0f));
                        drawRect.lrx = std::max(drawRect.lrx, int32_t(hlslpp::ceil(v.x).x * 4.0f));
                        drawRect.lry = std::max(drawRect.lry, int32_t(hlslpp::ceil(v.y).x * 4.0f));
                    }
                    drawRect = scissorRect.intersection(drawRect);
                    if (!drawRect.isNull()) {
                        fbPair.drawColorRect.merge(drawRect);
                        if (otherModeStack[otherModeStackSize - 1].zUpd()) {
                            fbPair.drawDepthRect.merge(drawRect);
                        }
                    }
                }
                drawCall.triangleCount++;
            }
            return true;
        }

        return false;
    }

    RSP::TriBatch RSP::beginTriBatch() {
        // Copy mode is not supported when drawing regular tris and crashes the hardware.
        const uint32_t cycleType = state->rdp->otherMode.cycleType();
        assert(cycleType != G_CYC_COPY);

        TriBatch batch;
        batch.geometryMode = geometryModeStack[geometryModeStackSize - 1];
        // Factor 5 cull semantics: both cull bits set (G_CULL_BOTH) means DOUBLE-SIDED, not "draw
        // nothing". The skybox dome is submitted this way and viewed from the inside; both faces must
        // draw (no CPU backface test here, no GPU cull in rt64_state) so every presented region is
        // covered by real dome pixels. Dropping it via the F3DEX cull-both early-out left the sky black.
        // (Superseded when f5Cull: the ucode's cull test only honors 0x2000 and ignores 0x1000, so
        // both bits = back-face cull; the double-sided path applies to other ucodes.)
        batch.doubleSided = !f5Cull && (batch.geometryMode & cullBothMask) == cullBothMask;
        batch.cullTestMask = f5Cull ? (cullBothMask & ~cullFrontMask) : cullBothMask;

        static const bool s_tpOn = rs64env::on("ROGUESQ_LOG_FACE_PROF", false);
        const bool tp = s_tpOn && g_tpInPair;
        const auto tb0 = tp ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        state->rdp->checkFramebufferPair();
        const auto tb1 = tp ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};

        // We must add the current projection again if we're not in the right state.
        const int workloadCursor = state->ext.workloadQueue->writeCursor;
        Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];
        FramebufferPair &fbPair = workload.fbPairs[workload.currentFramebufferPairIndex()];
        const Projection::Type projType = getCurrentProjectionType();
        if (!fbPair.inProjection(curViewProjIndex, projType)) {
            if (tp) g_tpAcc.bflush++;
            state->flush();
            addCurrentProjection(projType);
        }
        const auto tb2 = tp ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};

        // Check if the texture needs to be updated.
        auto &drawCall = state->drawCall;
        if ((drawCall.textureOn != textureState.on) || (drawCall.textureTile != textureState.tile) || (drawCall.textureLevels != textureState.levels)) {
            drawCall.textureOn = textureState.on;
            drawCall.textureTile = textureState.tile;
            drawCall.textureLevels = textureState.levels;
            state->updateDrawStatusAttribute(DrawAttribute::Texture);
        }
        const auto tb3 = tp ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};

        if (state->checkDrawState()) {
            if (tp) g_tpAcc.bdsload++;
            state->loadDrawState();
        }
        const auto tb4 = tp ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};

        batch.workload = &workload;
        batch.fbPair = &fbPair;
        batch.swapIndices = !f5Cull && (batch.geometryMode & cullBothMask) == cullFrontMask;
        batch.usesCulling = !batch.doubleSided && (batch.geometryMode & batch.cullTestMask) != 0;
        batch.zUpd = otherModeStack[otherModeStackSize - 1].zUpd();
        if (tp) {
            const auto tb5 = std::chrono::steady_clock::now();
            auto bns = [](const std::chrono::steady_clock::time_point &a, const std::chrono::steady_clock::time_point &b) {
                return (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count();
            };
            g_tpAcc.bfb += bns(tb0, tb1); g_tpAcc.bproj += bns(tb1, tb2); g_tpAcc.btex += bns(tb2, tb3);
            g_tpAcc.bds += bns(tb3, tb4); g_tpAcc.btail += bns(tb4, tb5);
        }
        return batch;
    }

    // Integer ceiling for texcoord/screen bounds: replaces the float ceilf call in the per-triangle path.
    static inline int32_t riCeilToInt(float v) {
        const int32_t i = int32_t(v);
        return (float(i) < v) ? (i + 1) : i;
    }

    bool RSP::drawPreparedTri(TriBatch &batch, uint32_t a, uint32_t b, uint32_t c, bool rawGlobalIndices, TriProfile *prof) {
        Workload &workload = *batch.workload;
        FramebufferPair &fbPair = *batch.fbPair;
        auto &drawCall = state->drawCall;
        auto &geometryMode = batch.geometryMode;

        // Swap the indices around if and only if front face culling is enabled.
        if (batch.swapIndices) {
            uint32_t swap = c;
            c = a;
            a = swap;
        }

        auto &faceIndices = workload.drawData.faceIndices;
        auto &viewProjIndices = workload.drawData.viewProjIndices;
        auto &worldIndices = workload.drawData.worldIndices;
        auto &posScreen = workload.drawData.posScreen;
        auto &tcFloats = workload.drawData.tcFloats;
        auto &minMatrix = drawCall.minWorldMatrix;
        auto &maxMatrix = drawCall.maxWorldMatrix;
        uint32_t globalIndices[3];
        if (rawGlobalIndices) {
            globalIndices[0] = a;
            globalIndices[1] = b;
            globalIndices[2] = c;
        }
        else {
            globalIndices[0] = indices[a];
            globalIndices[1] = indices[b];
            globalIndices[2] = indices[c];
            used[a] = used[b] = used[c] = true;
        }

        // Indicates the vertex has been used in a tri. Whatever routines modify the vertex afterwards must use a new index instead.

        // A triangle spanning more than three quarters of the 16-bit vertex range on an axis has a coordinate that wrapped: a glow the game bakes in camera space,
        // drawn past the stock draw distance, crossed +-32767 and became a line across the screen. The crosshair's own quad spans exactly half (+-16384), so it stays.
        // ROGUESQ_F5_WRAP_DROP=0 draws it.
        static const bool s_wrapDrop = rs64env::on("ROGUESQ_F5_WRAP_DROP", true);
        if (s_wrapDrop) {
            const auto &pf = workload.drawData.posFloats;
            for (int k = 0; k < 3; k++) {
                const float p0 = pf[globalIndices[0] * 3 + k];
                const float p1 = pf[globalIndices[1] * 3 + k];
                const float p2 = pf[globalIndices[2] * 3 + k];
                const float span = std::max({ p0, p1, p2 }) - std::min({ p0, p1, p2 });
                if (span > 49152.0f) {
                    return true;
                }
            }
        }

        bool clippedOut;
        const bool useClipCache = batch.clipFast && !rawGlobalIndices && (batch.clipFlags != nullptr) &&
            (a >= batch.clipBase) && (b >= batch.clipBase) && (c >= batch.clipBase) &&
            ((a - batch.clipBase) < batch.clipCount) && ((b - batch.clipBase) < batch.clipCount) && ((c - batch.clipBase) < batch.clipCount);
#ifdef __SWITCH__
        if (prof) {
            prof->t2 = ri_ticks();
        }
#endif
        if (useClipCache) {
            const uint8_t f0 = batch.clipFlags[a - batch.clipBase];
            const uint8_t f1 = batch.clipFlags[b - batch.clipBase];
            const uint8_t f2 = batch.clipFlags[c - batch.clipBase];
            const int farCount = int((f0 & 1u) != 0) + int((f1 & 1u) != 0) + int((f2 & 1u) != 0);
            const bool extreme = ((f0 | f1 | f2) & 6u) != 0;
            if ((a == b) || (b == c) || (a == c)) {
                clippedOut = clipTriangle(workload, fbPair, globalIndices, geometryMode, batch.doubleSided, batch.cullTestMask);
            }
            else if (farCount == 3) {
                clippedOut = true;
            }
            else if ((farCount > 0) || extreme) {
                clippedOut = clipTriangle(workload, fbPair, globalIndices, geometryMode, batch.doubleSided, batch.cullTestMask);
            }
            else {
                clippedOut = false;
            }
        }
        else {
            clippedOut = clipTriangle(workload, fbPair, globalIndices, geometryMode, batch.doubleSided, batch.cullTestMask);
        }
#ifdef __SWITCH__
        if (prof) {
            prof->t3 = ri_ticks();
        }
#endif
        if (clippedOut) {
            return true;
        }

        {
            // Track texcoords for all three vertices in one pass over the call's tiles (the per-vertex helper loops the tiles again).
            const auto &dc = state->drawCall;
            if (dc.tileCount > 0) {
                Workload &tcWorkload = state->ext.workloadQueue->workloads[state->ext.workloadQueue->writeCursor];
                const uint32_t tileBase = dc.tileIndex;
                for (uint32_t t = 0; t < dc.tileCount; t++) {
                    DrawCallTile &callTile = tcWorkload.drawData.callTiles[tileBase + t];
                    for (int i = 0; i < 3; i++) {
                        const uint32_t globalIndex = globalIndices[i];
                        const float u = tcFloats[globalIndex * 2 + 0];
                        const float v = tcFloats[globalIndex * 2 + 1];
                        callTile.minTexcoord.x = std::min(callTile.minTexcoord.x, int32_t(u));
                        callTile.minTexcoord.y = std::min(callTile.minTexcoord.y, int32_t(v));
                        callTile.maxTexcoord.x = std::max(callTile.maxTexcoord.x, riCeilToInt(u));
                        callTile.maxTexcoord.y = std::max(callTile.maxTexcoord.y, riCeilToInt(v));
                    }
                }
            }
            for (int i = 0; i < 3; i++) {
                const uint32_t globalIndex = globalIndices[i];
                faceIndices.push_back(globalIndices[i]);
                minMatrix = std::min(minMatrix, worldIndices[globalIndex]);
                maxMatrix = std::max(maxMatrix, worldIndices[globalIndex]);
            }
        }

        // A vertex with clip-space w <= 0 (at/behind the camera) makes its perspective-divided
        // posScreen garbage (divide by <= 0), corrupting both the backface-cull normal and the
        // posScreen-derived drawRect below. The GPU still rasterizes and near-plane-clips these tris
        // correctly (RSPProcessCS keeps w, RasterVS reconstructs clip space), so the only breakage is
        // this CPU present-region bookkeeping: a garbage/null drawColorRect drops the tri's region
        // from presentation and RDRAM writeback. Detect the case from the correct clip-space w in
        // posTransformed and fall back to the full scissor. Fixes camera-wrapping geometry whose tris
        // span the near plane (e.g. the RS64 skybox dome), which was invisible while all-positive-w
        // scene geometry rendered fine.
        const auto &posTransformed = workload.drawData.posTransformed;
        const float w0 = posTransformed[globalIndices[0]].w;
        const float w1 = posTransformed[globalIndices[1]].w;
        const float w2 = posTransformed[globalIndices[2]].w;
        const bool nearCrossing = (w0 <= 0.0f) || (w1 <= 0.0f) || (w2 <= 0.0f);

        bool visibleTri = true;
        if (batch.usesCulling && !nearCrossing) {
            const hlslpp::float3 &pa = posScreen[globalIndices[0]];
            const hlslpp::float3 &pb = posScreen[globalIndices[1]];
            const hlslpp::float3 &pc = posScreen[globalIndices[2]];
            const float ux = float(pb[0]) - float(pa[0]);
            const float uy = float(pb[1]) - float(pa[1]);
            const float vx = float(pc[0]) - float(pa[0]);
            const float vy = float(pc[1]) - float(pa[1]);
            visibleTri = ((vx * uy - vy * ux) >= 0.0f);
        }

        const FixedRect &scissorRect = state->rdp->scissorRectStack[state->rdp->scissorStackSize - 1];
        if (visibleTri && !scissorRect.isNull()) {
            fbPair.scissorRect.merge(scissorRect);

            FixedRect drawRect;
            if (nearCrossing) {
                // posScreen unusable; the GPU-clipped tri can land anywhere in the scissor.
                drawRect = scissorRect;
            }
            else {
                for (int i = 0; i < 3; i++) {
                    const hlslpp::float3 &v = posScreen[globalIndices[i]];
                    const float x = float(v[0]), y = float(v[1]);
                    drawRect.ulx = std::min(drawRect.ulx, int32_t(x * 4.0f));
                    drawRect.uly = std::min(drawRect.uly, int32_t(y * 4.0f));
                    drawRect.lrx = std::max(drawRect.lrx, riCeilToInt(x) * 4);
                    drawRect.lry = std::max(drawRect.lry, riCeilToInt(y) * 4);
                }
                drawRect = scissorRect.intersection(drawRect);
            }
            if (!drawRect.isNull()) {
                fbPair.drawColorRect.merge(drawRect);
                if (batch.zUpd) {
                    fbPair.drawDepthRect.merge(drawRect);
                }
            }
        }

        drawCall.triangleCount++;
        return false;
    }

    void RSP::drawIndexedTri(uint32_t a, uint32_t b, uint32_t c, bool rawGlobalIndices) {
#ifdef __SWITCH__
        const bool profOn = ri_prof_on();
        const uint64_t ri_t0 = profOn ? ri_ticks() : 0;
#endif
        TriBatch batch = beginTriBatch();
#ifdef __SWITCH__
        const uint64_t ri_t1 = profOn ? ri_ticks() : 0;
        TriProfile profile;
        profile.t0 = ri_t0;
        profile.t1 = ri_t1;
        const bool clippedOut = drawPreparedTri(batch, a, b, c, rawGlobalIndices, profOn ? &profile : nullptr);
        if (profOn) {
            const uint64_t ri_t2 = profile.t2, ri_t3 = profile.t3;
            const uint64_t ri_t4 = ri_ticks();
            g_ri_n++;
            g_ri_total += ri_t4 - ri_t0;
            g_ri_pre += ri_t1 - ri_t0;
            g_ri_clip += ri_t3 - ri_t2;
            g_ri_post += ri_t4 - ri_t3;
            if (clippedOut) {
                g_ri_drop++;
            }
            static uint64_t s_next = 200000;
            if (g_ri_n >= s_next) {
                const double n = (double)g_ri_n, f = 1000.0;   // ns per microsecond
                std::fprintf(stderr, "[riprof] tris=%llu total=%.3fus pre=%.3fus clip=%.3fus post=%.3fus | extreme=%.1f%% dropped=%.1f%% clk=%.0fns\n",
                    (unsigned long long)g_ri_n, g_ri_total / f / n, g_ri_pre / f / n, g_ri_clip / f / n, g_ri_post / f / n,
                    100.0 * g_ri_extreme / n, 100.0 * g_ri_drop / n, ri_clock_ns());
                g_ri_total = g_ri_pre = g_ri_clip = g_ri_post = g_ri_n = g_ri_drop = g_ri_extreme = 0;
                s_next = 200000;
            }
        }
#else
        drawPreparedTri(batch, a, b, c, rawGlobalIndices, nullptr);
#endif
    }

    bool RSP::setupTriBatchClip(TriBatch &batch, uint32_t baseSlot, uint32_t count, uint8_t *clipFlags) {
        static int s_clip = -1;
        if (s_clip < 0) {
            s_clip = rs64env::on("ROGUESQ_F5_NO_NEAR_CLIP") ? 0 : 1;
        }
        static const bool s_farClip = rs64env::on("ROGUESQ_F5_FAR_CLIP", true);
        batch.farClip = s_farClip;
        const bool vr = rs64_vr_active() != 0;
        if (!s_clip || vr) {
            return false;
        }
        constexpr float kNearW = 1e-4f;
        constexpr float kGuard = 2.0f;
        constexpr float kNearFraction = 0.25f;
        const hlslpp::float2 resScale = state->ext.sharedQueueResources->resolutionScale;
        const float widen = (float(resScale.y) > 0.0f) ? (float(resScale.x) / float(resScale.y)) : 1.0f;
        batch.guardX = std::max(kGuard, 1.25f * widen);
        batch.farDepth = ((farClipGeomMode != 0) && (batch.geometryMode == farClipGeomMode)) ? std::min(farClipDepth, farClipGeomDepth) : farClipDepth;
        const hlslpp::float4x4 &proj = projMatrixStack[projectionMatrixStackSize - 1];
        const float nzw = float(proj[2][2]) + float(proj[2][3]);
        const float nearEye = (nzw != 0.0f) ? -(float(proj[3][2]) + float(proj[3][3])) / nzw : 0.0f;
        const float gameNearW = nearEye * float(proj[2][3]) + float(proj[3][3]);
        batch.perspective = (float(proj[3][3]) == 0.0f) && (gameNearW > kNearW);
        batch.nearW = batch.perspective ? std::max(kNearW, kNearFraction * gameNearW) : kNearW;
        const auto &posTransformed = batch.workload->drawData.posTransformed;
        for (uint32_t k = 0; k < count; ++k) {
            const uint32_t gi = indices[baseSlot + k];
            const hlslpp::float4 &p = posTransformed[gi];
            const float px = float(p.x), py = float(p.y), pz = float(p.z), pw = float(p.w);
            uint8_t flags = 0;
            if (s_farClip && (pz > batch.farDepth * pw)) {
                flags |= 1u;
            }
            const bool nearOut = batch.perspective ? (pw < batch.nearW) : ((pw <= kNearW) || ((pz + pw) < 0.0f));
            if (nearOut) {
                flags |= 2u;
            }
            const float apx = (px < 0.0f) ? -px : px;
            const float apy = (py < 0.0f) ? -py : py;
            if ((apx > batch.guardX * pw) || (apy > kGuard * pw)) {
                flags |= 4u;
            }
            clipFlags[k] = flags;
        }
        batch.clipFast = true;
        batch.clipFlags = clipFlags;
        batch.clipBase = baseSlot;
        batch.clipCount = count;
        return true;
    }

    void RSP::drawIndexedTriPair(uint32_t a0, uint32_t b0, uint32_t c0, int32_t a1, int32_t b1, int32_t c1) {
        // Run 162: split the draw-push cost (tri part of [faceprof]) into beginTriBatch, clip setup, pairFast checks,
        // fast emit and the fallback path. Requires ROGUESQ_LOG_FACE_PROF=1. Log only.
        static const bool s_tpOn = rs64env::on("ROGUESQ_LOG_FACE_PROF", false);
        TriPairAcc &s_tp = g_tpAcc;
        auto tpNs = [](const std::chrono::steady_clock::time_point &a, const std::chrono::steady_clock::time_point &b) {
            return (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count();
        };
        auto tpReport = []() {
            if (g_tpAcc.n >= 3000) {
                const TriPairAcc &a = g_tpAcc;
                const double dn = double(a.n);
                std::fprintf(stderr, "[tripair] n=%llu avg=%.2fus begin=%.2f clip=%.2f chk=%.2f emit=%.2f fall=%.2f | fast=%llu fallN=%llu wide=%llu | bfb=%.2f bproj=%.2f btex=%.2f bds=%.2f btail=%.2f | bflush=%llu bdsload=%llu | fail: noclip=%llu tile=%llu scis=%llu far=%llu near=%llu guard=%llu world=%llu wrap=%llu\n",
                    (unsigned long long)a.n, double(a.begin + a.clip + a.chk + a.emit + a.fallNs) / dn / 1000.0,
                    double(a.begin) / dn / 1000.0, double(a.clip) / dn / 1000.0, double(a.chk) / dn / 1000.0,
                    double(a.emit) / dn / 1000.0, double(a.fallNs) / dn / 1000.0,
                    (unsigned long long)a.fast, (unsigned long long)a.fall, (unsigned long long)a.wide,
                    double(a.bfb) / dn / 1000.0, double(a.bproj) / dn / 1000.0, double(a.btex) / dn / 1000.0,
                    double(a.bds) / dn / 1000.0, double(a.btail) / dn / 1000.0,
                    (unsigned long long)a.bflush, (unsigned long long)a.bdsload,
                    (unsigned long long)a.rNoClipFast, (unsigned long long)a.rTile, (unsigned long long)a.rScis,
                    (unsigned long long)a.rFlagFar, (unsigned long long)a.rFlagNear, (unsigned long long)a.rFlagGuard,
                    (unsigned long long)a.rWorld, (unsigned long long)a.rWrap);
                g_tpAcc = TriPairAcc{};
            }
        };
        const auto tp0 = s_tpOn ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        const bool two = (a1 >= 0);
        uint32_t lo = std::min(a0, std::min(b0, c0));
        uint32_t hi = std::max(a0, std::max(b0, c0));
        if (two) {
            lo = std::min(lo, uint32_t(std::min(a1, std::min(b1, c1))));
            hi = std::max(hi, uint32_t(std::max(a1, std::max(b1, c1))));
        }
        if ((hi - lo) >= 8) {
            if (s_tpOn) s_tp.wide++;
            drawIndexedTri(a0, b0, c0);
            if (two) {
                drawIndexedTri(uint32_t(a1), uint32_t(b1), uint32_t(c1));
            }
            return;
        }
        g_tpInPair = s_tpOn;
        TriBatch batch = beginTriBatch();
        g_tpInPair = false;
        const auto tp1 = s_tpOn ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        uint8_t clipFlags[8] = {};
        setupTriBatchClip(batch, lo, hi - lo + 1, clipFlags);
        const auto tp2 = s_tpOn ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};

        // Run 113: one or two quads whose vertices have no clip flags and share one world matrix use the same
        // lean triangle emit as the terrain grid (no wrap/clip-cache/texcoord-tile loop per triangle).
        const uint32_t span = hi - lo + 1;
        Workload &workload = *batch.workload;
        FramebufferPair &fbPair = *batch.fbPair;
        auto &drawCall = state->drawCall;
        auto &worldIndices = workload.drawData.worldIndices;
        bool pairFast = batch.clipFast && (batch.clipFlags != nullptr) && (span <= 8) && (drawCall.tileCount <= 1) && (state->rdp->scissorStackSize > 0);
        if (s_tpOn && !pairFast) {
            if (!batch.clipFast || (batch.clipFlags == nullptr)) s_tp.rNoClipFast++;
            else if (drawCall.tileCount > 1) s_tp.rTile++;
            else s_tp.rScis++;
        }
        if (pairFast) {
            for (uint32_t k = 0; k < span; ++k) {
                if (clipFlags[k] != 0) {
                    pairFast = false;
                    if (s_tpOn) {
                        if (clipFlags[k] & 1u) s_tp.rFlagFar++;
                        if (clipFlags[k] & 2u) s_tp.rFlagNear++;
                        if (clipFlags[k] & 4u) s_tp.rFlagGuard++;
                    }
                    break;
                }
            }
        }
        uint32_t pairGlobal[8];
        uint16_t sharedWorld = 0;
        if (pairFast) {
            for (uint32_t k = 0; k < span; ++k) pairGlobal[k] = indices[lo + k];
            sharedWorld = worldIndices[pairGlobal[0]];
            for (uint32_t k = 1; k < span; ++k) {
                if (worldIndices[pairGlobal[k]] != sharedWorld) {
                    pairFast = false;
                    if (s_tpOn) s_tp.rWorld++;
                    break;
                }
            }
        }
        if (pairFast) {
            static const bool s_wrapDrop = rs64env::on("ROGUESQ_F5_WRAP_DROP", true);
            if (s_wrapDrop) {
                const auto &pfw = workload.drawData.posFloats;
                const uint32_t g0 = pairGlobal[0];
                float mn0 = pfw[g0 * 3 + 0], mx0 = mn0;
                float mn1 = pfw[g0 * 3 + 1], mx1 = mn1;
                float mn2 = pfw[g0 * 3 + 2], mx2 = mn2;
                for (uint32_t k = 1; k < span; ++k) {
                    const uint32_t g = pairGlobal[k];
                    const float x = pfw[g * 3 + 0], y = pfw[g * 3 + 1], z = pfw[g * 3 + 2];
                    if (x < mn0) mn0 = x; else if (x > mx0) mx0 = x;
                    if (y < mn1) mn1 = y; else if (y > mx1) mx1 = y;
                    if (z < mn2) mn2 = z; else if (z > mx2) mx2 = z;
                }
                if (((mx0 - mn0) > 49152.0f) || ((mx1 - mn1) > 49152.0f) || ((mx2 - mn2) > 49152.0f)) {
                    pairFast = false;
                    if (s_tpOn) s_tp.rWrap++;
                }
            }
        }
        const auto tp3 = s_tpOn ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        if (pairFast) {
            auto &posScreen = workload.drawData.posScreen;
            auto &tcFloats = workload.drawData.tcFloats;
            auto &faceIndices = workload.drawData.faceIndices;
            DrawCallTile *tile0 = (drawCall.tileCount == 1) ? &workload.drawData.callTiles[drawCall.tileIndex] : nullptr;
            int32_t tileMinX = INT32_MAX, tileMinY = INT32_MAX, tileMaxX = INT32_MIN, tileMaxY = INT32_MIN;
            bool tileUsed = false;
            const FixedRect &scissorRect = state->rdp->scissorRectStack[state->rdp->scissorStackSize - 1];
            const bool hasScissor = !scissorRect.isNull();
            const bool zUpd = batch.zUpd;
            const bool swapIndices = batch.swapIndices;
            const bool usesCulling = batch.usesCulling;
            uint16_t &minMatrix = drawCall.minWorldMatrix;
            uint16_t &maxMatrix = drawCall.maxWorldMatrix;
            uint32_t &triangleCount = drawCall.triangleCount;
            auto fastTri = [&](uint32_t a, uint32_t b, uint32_t c) {
                if (swapIndices) { const uint32_t sw = c; c = a; a = sw; }
                const uint32_t ga = indices[a], gb = indices[b], gc = indices[c];
                used[a] = used[b] = used[c] = true;
                if (tile0 != nullptr) {
                    tileUsed = true;
                    const float ua = tcFloats[ga * 2 + 0], va = tcFloats[ga * 2 + 1];
                    const float ub = tcFloats[gb * 2 + 0], vb = tcFloats[gb * 2 + 1];
                    const float uc = tcFloats[gc * 2 + 0], vc = tcFloats[gc * 2 + 1];
                    const int32_t mnx = int32_t(std::min(ua, std::min(ub, uc)));
                    const int32_t mny = int32_t(std::min(va, std::min(vb, vc)));
                    const int32_t mxx = riCeilToInt(std::max(ua, std::max(ub, uc)));
                    const int32_t mxy = riCeilToInt(std::max(va, std::max(vb, vc)));
                    if (mnx < tileMinX) tileMinX = mnx;
                    if (mny < tileMinY) tileMinY = mny;
                    if (mxx > tileMaxX) tileMaxX = mxx;
                    if (mxy > tileMaxY) tileMaxY = mxy;
                }
                faceIndices.push_back(ga);
                faceIndices.push_back(gb);
                faceIndices.push_back(gc);
                if (sharedWorld < minMatrix) minMatrix = sharedWorld;
                if (sharedWorld > maxMatrix) maxMatrix = sharedWorld;
                bool visibleTri = true;
                if (usesCulling) {
                    const hlslpp::float3 &pa = posScreen[ga];
                    const hlslpp::float3 &pb = posScreen[gb];
                    const hlslpp::float3 &pc = posScreen[gc];
                    const float ux = float(pb[0]) - float(pa[0]);
                    const float uy = float(pb[1]) - float(pa[1]);
                    const float vx = float(pc[0]) - float(pa[0]);
                    const float vy = float(pc[1]) - float(pa[1]);
                    visibleTri = ((vx * uy - vy * ux) >= 0.0f);
                }
                if (visibleTri && hasScissor) {
                    fbPair.scissorRect.merge(scissorRect);
                    FixedRect drawRect;
                    for (int i = 0; i < 3; ++i) {
                        const hlslpp::float3 &v = posScreen[(i == 0) ? ga : ((i == 1) ? gb : gc)];
                        const float x = float(v[0]), y = float(v[1]);
                        drawRect.ulx = std::min(drawRect.ulx, int32_t(x * 4.0f));
                        drawRect.uly = std::min(drawRect.uly, int32_t(y * 4.0f));
                        drawRect.lrx = std::max(drawRect.lrx, riCeilToInt(x) * 4);
                        drawRect.lry = std::max(drawRect.lry, riCeilToInt(y) * 4);
                    }
                    drawRect = scissorRect.intersection(drawRect);
                    if (!drawRect.isNull()) {
                        fbPair.drawColorRect.merge(drawRect);
                        if (zUpd) {
                            fbPair.drawDepthRect.merge(drawRect);
                        }
                    }
                }
                triangleCount++;
            };
            fastTri(a0, b0, c0);
            if (two) {
                fastTri(uint32_t(a1), uint32_t(b1), uint32_t(c1));
            }
            if ((tile0 != nullptr) && tileUsed) {
                tile0->minTexcoord.x = std::min(tile0->minTexcoord.x, tileMinX);
                tile0->minTexcoord.y = std::min(tile0->minTexcoord.y, tileMinY);
                tile0->maxTexcoord.x = std::max(tile0->maxTexcoord.x, tileMaxX);
                tile0->maxTexcoord.y = std::max(tile0->maxTexcoord.y, tileMaxY);
            }
            if (s_tpOn) {
                const auto tpE = std::chrono::steady_clock::now();
                s_tp.n++; s_tp.fast++;
                s_tp.begin += tpNs(tp0, tp1); s_tp.clip += tpNs(tp1, tp2); s_tp.chk += tpNs(tp2, tp3); s_tp.emit += tpNs(tp3, tpE);
                tpReport();
            }
            return;
        }
        drawPreparedTri(batch, a0, b0, c0, false, nullptr);
        if (two) {
            drawPreparedTri(batch, uint32_t(a1), uint32_t(b1), uint32_t(c1), false, nullptr);
        }
        if (s_tpOn) {
            const auto tpE = std::chrono::steady_clock::now();
            s_tp.n++; s_tp.fall++;
            s_tp.begin += tpNs(tp0, tp1); s_tp.clip += tpNs(tp1, tp2); s_tp.chk += tpNs(tp2, tp3); s_tp.fallNs += tpNs(tp3, tpE);
            tpReport();
        }
    }

    // Switch F5 fast path draw: no CPU clip or cull per triangle. The vertex shader transforms and clips
    // (near/far/sides); the state culling flag culls. Only the wrap guard, texcoord bounds, matrix range,
    // triangle count and a conservative scissor dirty rect are kept.
    void RSP::drawIndexedFaceNoClip(uint32_t a0, uint32_t b0, uint32_t c0, int32_t a1, int32_t b1, int32_t c1) {
        const bool two = (a1 >= 0);
        TriBatch batch = beginTriBatch();
        Workload &workload = *batch.workload;
        FramebufferPair &fbPair = *batch.fbPair;
        auto &drawCall = state->drawCall;
        const bool swapIndices = batch.swapIndices;
        auto &faceIndices = workload.drawData.faceIndices;
        auto &tcFloats = workload.drawData.tcFloats;
        auto &posFloats = workload.drawData.posFloats;
        auto &worldIndices = workload.drawData.worldIndices;
        const uint32_t tileBase = drawCall.tileIndex;
        const uint32_t tileCount = drawCall.tileCount;
        int32_t tileMinX[8], tileMinY[8], tileMaxX[8], tileMaxY[8];
        bool tileUsed = false;
        for (uint32_t t = 0; (t < tileCount) && (t < 8); t++) {
            tileMinX[t] = INT32_MAX;
            tileMinY[t] = INT32_MAX;
            tileMaxX[t] = INT32_MIN;
            tileMaxY[t] = INT32_MIN;
        }
        bool emitted = false;
        uint16_t &minMatrix = drawCall.minWorldMatrix;
        uint16_t &maxMatrix = drawCall.maxWorldMatrix;
        uint32_t &triangleCount = drawCall.triangleCount;
        auto emit = [&](uint32_t a, uint32_t b, uint32_t c) {
            if (swapIndices) {
                const uint32_t sw = a;
                a = c;
                c = sw;
            }
            const uint32_t ga = indices[a], gb = indices[b], gc = indices[c];
            used[a] = used[b] = used[c] = true;
            static const bool s_wrapDrop = rs64env::on("ROGUESQ_F5_WRAP_DROP", true);
            if (s_wrapDrop) {
                const float x0 = posFloats[ga * 3 + 0], y0 = posFloats[ga * 3 + 1], z0 = posFloats[ga * 3 + 2];
                const float x1 = posFloats[gb * 3 + 0], y1 = posFloats[gb * 3 + 1], z1 = posFloats[gb * 3 + 2];
                const float x2 = posFloats[gc * 3 + 0], y2 = posFloats[gc * 3 + 1], z2 = posFloats[gc * 3 + 2];
                const float mnx = std::min(x0, std::min(x1, x2)), mxx = std::max(x0, std::max(x1, x2));
                const float mny = std::min(y0, std::min(y1, y2)), mxy = std::max(y0, std::max(y1, y2));
                const float mnz = std::min(z0, std::min(z1, z2)), mxz = std::max(z0, std::max(z1, z2));
                if (((mxx - mnx) > 49152.0f) || ((mxy - mny) > 49152.0f) || ((mxz - mnz) > 49152.0f)) {
                    return;
                }
            }
            if (tileCount > 0) {
                tileUsed = true;
                const float ua = tcFloats[ga * 2 + 0], va = tcFloats[ga * 2 + 1];
                const float ub = tcFloats[gb * 2 + 0], vb = tcFloats[gb * 2 + 1];
                const float uc = tcFloats[gc * 2 + 0], vc = tcFloats[gc * 2 + 1];
                const int32_t mnx = int32_t(std::min(ua, std::min(ub, uc)));
                const int32_t mny = int32_t(std::min(va, std::min(vb, vc)));
                const int32_t mxx = riCeilToInt(std::max(ua, std::max(ub, uc)));
                const int32_t mxy = riCeilToInt(std::max(va, std::max(vb, vc)));
                for (uint32_t t = 0; (t < tileCount) && (t < 8); t++) {
                    if (mnx < tileMinX[t]) tileMinX[t] = mnx;
                    if (mny < tileMinY[t]) tileMinY[t] = mny;
                    if (mxx > tileMaxX[t]) tileMaxX[t] = mxx;
                    if (mxy > tileMaxY[t]) tileMaxY[t] = mxy;
                }
            }
            faceIndices.push_back(ga);
            faceIndices.push_back(gb);
            faceIndices.push_back(gc);
            const uint16_t world = worldIndices[ga];
            if (world < minMatrix) minMatrix = world;
            if (world > maxMatrix) maxMatrix = world;
            triangleCount++;
            emitted = true;
        };
        emit(a0, b0, c0);
        if (two) {
            emit(uint32_t(a1), uint32_t(b1), uint32_t(c1));
        }
        if (tileUsed) {
            for (uint32_t t = 0; (t < tileCount) && (t < 8); t++) {
                DrawCallTile &callTile = workload.drawData.callTiles[tileBase + t];
                callTile.minTexcoord.x = std::min(callTile.minTexcoord.x, tileMinX[t]);
                callTile.minTexcoord.y = std::min(callTile.minTexcoord.y, tileMinY[t]);
                callTile.maxTexcoord.x = std::max(callTile.maxTexcoord.x, tileMaxX[t]);
                callTile.maxTexcoord.y = std::max(callTile.maxTexcoord.y, tileMaxY[t]);
            }
        }
        if (emitted) {
            const FixedRect &scissorRect = state->rdp->scissorRectStack[state->rdp->scissorStackSize - 1];
            if (!scissorRect.isNull()) {
                fbPair.scissorRect.merge(scissorRect);
                fbPair.drawColorRect.merge(scissorRect);
                if (batch.zUpd) {
                    fbPair.drawDepthRect.merge(scissorRect);
                }
            }
        }
    }

    void RSP::drawIndexedTriGrid(uint32_t baseSlot, uint32_t cellsPerSide) {
        const uint32_t cols = cellsPerSide + 1;
        const uint32_t gridVerts = cols * cols;
        if ((baseSlot + gridVerts) > RSP_MAX_VERTICES) {
            for (uint32_t rr = 0; rr < cellsPerSide; ++rr) {
                for (uint32_t cc = 0; cc < cellsPerSide; ++cc) {
                    const uint32_t v0 = baseSlot + rr * cols + cc;
                    const uint32_t v2 = baseSlot + (rr + 1) * cols + cc;
                    drawIndexedTri(v0, v2 + 1, v2);
                    drawIndexedTri(v0, v0 + 1, v2 + 1);
                }
            }
            return;
        }
#ifdef __SWITCH__
        if (ri_prof_on()) {
            for (uint32_t rr = 0; rr < cellsPerSide; ++rr) {
                for (uint32_t cc = 0; cc < cellsPerSide; ++cc) {
                    const uint32_t v0 = baseSlot + rr * cols + cc;
                    const uint32_t v2 = baseSlot + (rr + 1) * cols + cc;
                    drawIndexedTri(v0, v2 + 1, v2);
                    drawIndexedTri(v0, v0 + 1, v2 + 1);
                }
            }
            return;
        }
#endif
        TriBatch batch = beginTriBatch();
        uint8_t clipFlags[RSP_MAX_VERTICES];
        setupTriBatchClip(batch, baseSlot, gridVerts, clipFlags);

        // Run 111: the whole grid is one vertex batch under one transform, so a cell whose four corners have no clip flags
        // (most terrain cells) skips the per-triangle clip-cache, wrap-drop, near-crossing and tile lookup work of drawPreparedTri.
        // Cells with any flag, or grids with a wide span, mixed world indices or more than one tile, keep the general path.
        Workload &workload = *batch.workload;
        FramebufferPair &fbPair = *batch.fbPair;
        auto &drawCall = state->drawCall;
        auto &posScreen = workload.drawData.posScreen;
        auto &posFloats = workload.drawData.posFloats;
        auto &tcFloats = workload.drawData.tcFloats;
        auto &worldIndices = workload.drawData.worldIndices;
        auto &faceIndices = workload.drawData.faceIndices;
        bool gridFast = batch.clipFast && (batch.clipFlags != nullptr) && (drawCall.tileCount <= 1) && (state->rdp->scissorStackSize > 0);
        if (gridFast) {
            static const bool s_wrapDrop = rs64env::on("ROGUESQ_F5_WRAP_DROP", true);
            if (s_wrapDrop) {
                const uint32_t g0 = indices[baseSlot];
                float mn0 = posFloats[g0 * 3 + 0], mx0 = mn0;
                float mn1 = posFloats[g0 * 3 + 1], mx1 = mn1;
                float mn2 = posFloats[g0 * 3 + 2], mx2 = mn2;
                for (uint32_t k = 1; k < gridVerts; ++k) {
                    const uint32_t g = indices[baseSlot + k];
                    const float x = posFloats[g * 3 + 0], y = posFloats[g * 3 + 1], z = posFloats[g * 3 + 2];
                    if (x < mn0) mn0 = x; else if (x > mx0) mx0 = x;
                    if (y < mn1) mn1 = y; else if (y > mx1) mx1 = y;
                    if (z < mn2) mn2 = z; else if (z > mx2) mx2 = z;
                }
                if (((mx0 - mn0) > 49152.0f) || ((mx1 - mn1) > 49152.0f) || ((mx2 - mn2) > 49152.0f)) {
                    gridFast = false;
                }
            }
        }
        uint16_t sharedWorld = 0;
        if (gridFast) {
            sharedWorld = worldIndices[indices[baseSlot]];
            for (uint32_t k = 1; k < gridVerts; ++k) {
                if (worldIndices[indices[baseSlot + k]] != sharedWorld) {
                    gridFast = false;
                    break;
                }
            }
        }
        if (!gridFast) {
            for (uint32_t rr = 0; rr < cellsPerSide; ++rr) {
                for (uint32_t cc = 0; cc < cellsPerSide; ++cc) {
                    const uint32_t v0 = baseSlot + rr * cols + cc;
                    const uint32_t v2 = baseSlot + (rr + 1) * cols + cc;
                    drawPreparedTri(batch, v0, v2 + 1, v2, false, nullptr);
                    drawPreparedTri(batch, v0, v0 + 1, v2 + 1, false, nullptr);
                }
            }
            return;
        }

        DrawCallTile *tile0 = (drawCall.tileCount == 1) ? &workload.drawData.callTiles[drawCall.tileIndex] : nullptr;
        int32_t tileMinX = INT32_MAX, tileMinY = INT32_MAX, tileMaxX = INT32_MIN, tileMaxY = INT32_MIN;
        bool tileUsed = false;
        const FixedRect &scissorRect = state->rdp->scissorRectStack[state->rdp->scissorStackSize - 1];
        const bool hasScissor = !scissorRect.isNull();
        const bool zUpd = batch.zUpd;
        const bool swapIndices = batch.swapIndices;
        const bool usesCulling = batch.usesCulling;
        uint16_t &minMatrix = drawCall.minWorldMatrix;
        uint16_t &maxMatrix = drawCall.maxWorldMatrix;
        uint32_t &triangleCount = drawCall.triangleCount;
        auto fastTri = [&](uint32_t a, uint32_t b, uint32_t c) {
            if (swapIndices) { const uint32_t sw = c; c = a; a = sw; }
            const uint32_t ga = indices[a], gb = indices[b], gc = indices[c];
            used[a] = used[b] = used[c] = true;
            if (tile0 != nullptr) {
                tileUsed = true;
                const float ua = tcFloats[ga * 2 + 0], va = tcFloats[ga * 2 + 1];
                const float ub = tcFloats[gb * 2 + 0], vb = tcFloats[gb * 2 + 1];
                const float uc = tcFloats[gc * 2 + 0], vc = tcFloats[gc * 2 + 1];
                const int32_t mnx = int32_t(std::min(ua, std::min(ub, uc)));
                const int32_t mny = int32_t(std::min(va, std::min(vb, vc)));
                const int32_t mxx = riCeilToInt(std::max(ua, std::max(ub, uc)));
                const int32_t mxy = riCeilToInt(std::max(va, std::max(vb, vc)));
                if (mnx < tileMinX) tileMinX = mnx;
                if (mny < tileMinY) tileMinY = mny;
                if (mxx > tileMaxX) tileMaxX = mxx;
                if (mxy > tileMaxY) tileMaxY = mxy;
            }
            faceIndices.push_back(ga);
            faceIndices.push_back(gb);
            faceIndices.push_back(gc);
            if (sharedWorld < minMatrix) minMatrix = sharedWorld;
            if (sharedWorld > maxMatrix) maxMatrix = sharedWorld;
            bool visibleTri = true;
            if (usesCulling) {
                const hlslpp::float3 &pa = posScreen[ga];
                const hlslpp::float3 &pb = posScreen[gb];
                const hlslpp::float3 &pc = posScreen[gc];
                const float ux = float(pb[0]) - float(pa[0]);
                const float uy = float(pb[1]) - float(pa[1]);
                const float vx = float(pc[0]) - float(pa[0]);
                const float vy = float(pc[1]) - float(pa[1]);
                visibleTri = ((vx * uy - vy * ux) >= 0.0f);
            }
            if (visibleTri && hasScissor) {
                fbPair.scissorRect.merge(scissorRect);
                FixedRect drawRect;
                for (int i = 0; i < 3; ++i) {
                    const hlslpp::float3 &v = posScreen[(i == 0) ? ga : ((i == 1) ? gb : gc)];
                    const float x = float(v[0]), y = float(v[1]);
                    drawRect.ulx = std::min(drawRect.ulx, int32_t(x * 4.0f));
                    drawRect.uly = std::min(drawRect.uly, int32_t(y * 4.0f));
                    drawRect.lrx = std::max(drawRect.lrx, riCeilToInt(x) * 4);
                    drawRect.lry = std::max(drawRect.lry, riCeilToInt(y) * 4);
                }
                drawRect = scissorRect.intersection(drawRect);
                if (!drawRect.isNull()) {
                    fbPair.drawColorRect.merge(drawRect);
                    if (zUpd) {
                        fbPair.drawDepthRect.merge(drawRect);
                    }
                }
            }
            triangleCount++;
        };
        for (uint32_t rr = 0; rr < cellsPerSide; ++rr) {
            const uint32_t row = rr * cols;
            for (uint32_t cc = 0; cc < cellsPerSide; ++cc) {
                const uint32_t k0 = row + cc;
                const uint32_t k1 = k0 + 1;
                const uint32_t k2 = k0 + cols;
                const uint32_t k3 = k2 + 1;
                if ((clipFlags[k0] | clipFlags[k1] | clipFlags[k2] | clipFlags[k3]) != 0) {
                    drawPreparedTri(batch, baseSlot + k0, baseSlot + k3, baseSlot + k2, false, nullptr);
                    drawPreparedTri(batch, baseSlot + k0, baseSlot + k1, baseSlot + k3, false, nullptr);
                    continue;
                }
                fastTri(baseSlot + k0, baseSlot + k3, baseSlot + k2);
                fastTri(baseSlot + k0, baseSlot + k1, baseSlot + k3);
            }
        }
        if ((tile0 != nullptr) && tileUsed) {
            tile0->minTexcoord.x = std::min(tile0->minTexcoord.x, tileMinX);
            tile0->minTexcoord.y = std::min(tile0->minTexcoord.y, tileMinY);
            tile0->maxTexcoord.x = std::max(tile0->maxTexcoord.x, tileMaxX);
            tile0->maxTexcoord.y = std::max(tile0->maxTexcoord.y, tileMaxY);
        }
    }

    void RSP::drawIndexedTri(uint32_t a, uint32_t b, uint32_t c) {
        drawIndexedTri(a, b, c, false);
    }

    void RSP::setViewportAlign(uint16_t ori, int16_t offx, int16_t offy) {
        extended.global.viewportOrigin = ori;
        extended.global.viewportOffsetX = offx;
        extended.global.viewportOffsetY = offy;
    }

    void RSP::vertexTestZ(uint8_t vtxIndex) {
        extended.drawExtendedType = DrawExtendedType::VertexTestZ;
        extended.drawExtendedData.vertexTestZ.vertexIndex = indices[vtxIndex];
        state->updateDrawStatusAttribute(DrawAttribute::ExtendedType);
        drawIndexedTri(vtxIndex, vtxIndex, vtxIndex, false);
        extended.drawExtendedType = DrawExtendedType::None;
        state->updateDrawStatusAttribute(DrawAttribute::ExtendedType);
    }

    void RSP::endVertexTestZ() {
        uint32_t vtxIndex = extended.drawExtendedData.vertexTestZ.vertexIndex;
        extended.drawExtendedType = DrawExtendedType::EndVertexTestZ;
        state->updateDrawStatusAttribute(DrawAttribute::ExtendedType);
        drawIndexedTri(vtxIndex, vtxIndex, vtxIndex, true);
        extended.drawExtendedType = DrawExtendedType::None;
        state->updateDrawStatusAttribute(DrawAttribute::ExtendedType);
    }

    void RSP::matrixId(uint32_t id, bool push, bool proj, bool decompose, uint8_t pos, uint8_t rot, uint8_t scale, uint8_t skew, uint8_t persp, uint8_t vpos, uint8_t vtc, uint8_t tile, uint8_t lookat, uint8_t order, uint8_t aspect, uint8_t editable, bool idIsAddress, bool editGroup) {
        assert((idIsAddress == editGroup) && "This case is not supported yet.");

        auto setGroupProperties = [=](TransformGroup* dstGroup, bool newGroup) {
            if (newGroup || (dstGroup->editable == G_EX_EDIT_ALLOW)) {
                dstGroup->decompose = decompose;
                dstGroup->positionInterpolation = pos;
                dstGroup->rotationInterpolation = rot;
                dstGroup->scaleInterpolation = scale;
                dstGroup->skewInterpolation = skew;
                dstGroup->perspectiveInterpolation = persp;
                dstGroup->vertexInterpolation = vpos;
                dstGroup->texcoordInterpolation = vtc;
                dstGroup->tileInterpolation = tile;
                dstGroup->lookAtInterpolation = lookat;
                dstGroup->ordering = order;
                dstGroup->aspectMode = aspect;
                dstGroup->editable = editable;
            }
        };

        if (idIsAddress && editGroup) {
            const uint32_t rdramAddress = fromSegmentedMasked(id);
            const int workloadCursor = state->ext.workloadQueue->writeCursor;
            Workload &workload = state->ext.workloadQueue->workloads[workloadCursor];

            auto range = workload.physicalAddressTransformMap.equal_range(rdramAddress);
            for (auto it = range.first; it != range.second; it++) {
                uint32_t matrix_id = it->second;
                if (proj && (matrix_id < workload.drawData.viewProjTransformGroups.size())) {
                    uint32_t groupIndex = workload.drawData.viewProjTransformGroups[matrix_id];
                    setGroupProperties(&workload.drawData.transformGroups[groupIndex], false);
                }
                else if (matrix_id < workload.drawData.worldTransformGroups.size()) {
                    uint32_t groupIndex = workload.drawData.worldTransformGroups[matrix_id];
                    setGroupProperties(&workload.drawData.transformGroups[groupIndex], false);
                }
            }
        }
        else {
            auto &stack = proj ? extended.viewProjMatrixIdStack : extended.modelMatrixIdStack;
            int &stackSize = proj ? extended.viewProjMatrixIdStackSize : extended.modelMatrixIdStackSize;
            bool &stackChanged = proj ? extended.viewProjMatrixIdStackChanged : extended.modelMatrixIdStackChanged;
            if (push) {
                if (size_t(stackSize) < stack.size()) {
                    stackSize++;
                }
                else {
                    assert(false && "Stack is full.");
                }
            }

            const int stackIndex = stackSize - 1;
            TransformGroup* dstGroup = &stack[stackIndex];
            dstGroup->matrixId = id;
            setGroupProperties(dstGroup, true);
            stackChanged = true;
        }
    }

    void RSP::popMatrixId(uint8_t count, bool proj) {
        int &stackSize = proj ? extended.viewProjMatrixIdStackSize : extended.modelMatrixIdStackSize;
        bool &stackChanged = proj ? extended.viewProjMatrixIdStackChanged : extended.modelMatrixIdStackChanged;
        assert((count <= stackSize) && "Pop has requested a larger amount of matrices than the ones present in the stack.");
        while ((count > 0) && (stackSize > 1)) {
            count--;
            stackSize--;
            stackChanged = true;
        }
    }

    void RSP::forceBranch(bool force) {
        extended.forceBranch = force;
    }

    void RSP::clearExtended() {
        extended.drawExtendedType = DrawExtendedType::None;
        extended.drawExtendedData = {};
        extended.viewportOriginStack[0] = G_EX_ORIGIN_NONE;
        extended.global.viewportOrigin = G_EX_ORIGIN_NONE;
        extended.global.viewportOffsetX = 0;
        extended.global.viewportOffsetY = 0;
        extended.modelMatrixIdStack[0] = TransformGroup();
        extended.modelMatrixIdStackSize = 1;
        extended.modelMatrixIdStackChanged = false;
        extended.curModelMatrixIdGroupIndex = 0;
        extended.viewProjMatrixIdStack[0] = TransformGroup();
        extended.viewProjMatrixIdStackSize = 1;
        extended.viewProjMatrixIdStackChanged = false;
        extended.curViewProjMatrixIdGroupIndex = 0;
        extended.viewMatrix = hlslpp::float4x4::identity();
        extended.projMatrix = hlslpp::float4x4::identity();
        extended.viewProjMatrix = hlslpp::float4x4::identity();
        extended.invViewMatrix = hlslpp::float4x4::identity();
        extended.invProjMatrix = hlslpp::float4x4::identity();
        extended.invViewProjMatrix = hlslpp::float4x4::identity();
        extended.vertexAddresses = {};
        extended.baseSegmentAddresses = {};
        extended.vertexSegmentEnabled = {};
        extended.forceBranch = false;
    }

    void RSP::setGBI(GBI *gbi) {
        NoN = gbi->flags.NoN;
        if (gbi->ucode == GBIUCode::F3DFACTOR5) {
            f5Cull = true;
        } else {
            f5Cull = false;
        }
        cullBothMask = gbi->constants[F3DENUM::G_CULL_BOTH];
        cullFrontMask = gbi->constants[F3DENUM::G_CULL_FRONT];
        projMask = gbi->constants[F3DENUM::G_MTX_PROJECTION];
        loadMask = gbi->constants[F3DENUM::G_MTX_LOAD];
        pushMask = gbi->constants[F3DENUM::G_MTX_PUSH];
        shadingSmoothMask = gbi->constants[F3DENUM::G_SHADING_SMOOTH];
    }

    void RSP::setNoN(bool NoN) {
        if (this->NoN != NoN) {
            state->flush();
            this->NoN = NoN;
        }
    }
};
