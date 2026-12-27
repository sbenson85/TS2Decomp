#pragma once
// rwfx: the render context a geometry node's Render draws through, with dynamic vertex arrays whose locks are real
// buffers (lane 261127x, from the cLightSnowGeometryNode fixture of lane 261127m; used by tests/sg_light_snow_fixture.h
// and tests/sg_pool_water_node.cpp).
//
//   struct World : rwfx::RenderWorld { ... };   // the test's world holds one
//   w.ResetFakes(rng, 808);                     // ids 808 device, 809 state, 810-813 dynamic arrays, 814 declaration
//   w.ResetBuffers(0x76000000, 0x75000000);     // the locks filled with 0xcd and the context zeroed, both ranged
//   w.Context()                                 // cGeometryRenderContext: mDevice, mState, mVertices(B), mIndices(B)
//
// The fakes are tests/sg_geometry_node_device_fx.h's tables: the device (nGZGraphic4::cIDeviceDX, 32
// DrawIndexedPrimitive), the state (cIDeviceState 11 ApplyStateBlock, 16 SetVertexDeclaration, 17 SetStreamSource, 18
// SetIndices), the context's four dynamic arrays (cIDynamicVertexArray 15 Lock answering the array's own buffer of
// kDynamicBytes, 16 Unlock, 20 Reserve with a running start in value[1] (0-63 per seed), 21 GetCapacity value[0] (drawn
// per seed)) and a declaration (cIVertexDeclarationDX 6 IsCreated, 11 GetStreamSize, 12 GetFormat).
#include "sg_geometry_node_device_fx.h"

#include "code_patch.h"

#include <cstring>
#include <random>

namespace rwfx {

using drawfx::Fake;

constexpr unsigned kDynamicBytes = 0x2000;

struct RenderWorld {
    Fake device, state, dynamics[4], declaration;
    alignas(16) uint8_t dynamicLock[4][kDynamicBytes];
    alignas(16) uint8_t context[sizeof(nGZSceneGraph::cGeometryRenderContext)];

    // `firstId`..: the device, the state, the four dynamic arrays (their capacity and next start drawn from `rng`, in
    // that order per array), the declaration.
    void ResetFakes(std::mt19937 &rng, uint32_t firstId);
    // The locks filled with 0xcd (dynamic array i ranged `dynamicTag | i << 16`), the context zeroed (ranged
    // `contextTag`) and pointed at the fakes.
    void ResetBuffers(uint32_t dynamicTag, uint32_t contextTag);
    nGZSceneGraph::cGeometryRenderContext *Context()
    {
        return reinterpret_cast<nGZSceneGraph::cGeometryRenderContext *>(context);
    }
};

inline RenderWorld *gRender = nullptr; // the world ResetFakes last ran on (the lock handler's)

// cIDynamicVertexArray::Lock: the array's own buffer.
inline uint32_t DynamicLock(Fake &self, const uint32_t *)
{
    return drawfx::P(gRender->dynamicLock[&self - gRender->dynamics]);
}

inline void RenderWorld::ResetFakes(std::mt19937 &rng, uint32_t firstId)
{
    gRender = this;
    device.Reset<devfx::kDevice>(firstId);
    state.Reset<devfx::kState>(firstId + 1);
    for (unsigned i = 0; i < 4; ++i) {
        Fake &f = dynamics[i];
        f.Reset<devfx::kDynamic>(firstId + 2 + i);
        f.On(15, &DynamicLock);
        f.On(20, &devfx::Reserve);
        f.On(21, &devfx::Capacity);
        f.value[0] = rng();
        f.value[1] = rng() % 64;
    }
    declaration.Reset<devfx::kDeclaration>(firstId + 6);
}

inline void RenderWorld::ResetBuffers(uint32_t dynamicTag, uint32_t contextTag)
{
    std::memset(dynamicLock, 0xcd, sizeof dynamicLock);
    std::memset(context, 0, sizeof context);
    for (unsigned i = 0; i < 4; ++i) drawfx::AddRange(dynamicLock[i], kDynamicBytes, dynamicTag | (i << 16));
    drawfx::AddRange(context, sizeof context, contextTag);
    auto *ctx = Context();
    ctx->mDevice = reinterpret_cast<decltype(ctx->mDevice)>(&device);
    ctx->mState = reinterpret_cast<decltype(ctx->mState)>(&state);
    ctx->mVertices = reinterpret_cast<decltype(ctx->mVertices)>(&dynamics[0]);
    ctx->mVerticesB = reinterpret_cast<decltype(ctx->mVerticesB)>(&dynamics[1]);
    ctx->mIndices = reinterpret_cast<decltype(ctx->mIndices)>(&dynamics[2]);
    ctx->mIndicesB = reinterpret_cast<decltype(ctx->mIndicesB)>(&dynamics[3]);
}

// A destructor run's deletes: how many, then per delete its size and whether the block is `base`.
inline void NoteDeletes(const shape::DeleteRecorder &deletes, const uint8_t *base)
{
    drawfx::Call c;
    c.note = "deletes";
    c.words.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        c.words.push_back(deletes.At(i).size);
        c.words.push_back(deletes.At(i).block == base);
    }
    drawfx::gLog.push_back(std::move(c));
}

} // namespace rwfx
