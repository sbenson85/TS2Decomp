#pragma once
// nGZSceneGraph::cShaderDynamicRectPreRenderStrategy (lane 261126v, scenegraph SG-MATDEF): a shader pass's pre-render
// strategy (the pass's part mapper, ShaderPass::mStrategy) that draws a screen rectangle instead of the item's own geometry.
// It keeps one cDynamicGeometryRect and, for each frame the pass draws, a copy of the frame's draw item with the rect
// as its geometry and an identity placement.
//
// The material's shader makes it through the COM director (class 0x6ced5005, factory 0xaa8b30, hooked: the game builds
// ours), and the game then reaches its bodies only through our vtable, so the image's constructors, destructor and slot
// bodies are in effect through the factory hook (db/status/cShaderDynamicRectPreRenderStrategy.jsonl).
//
// The image's hierarchy (RTTI): cShaderDynamicRectPreRenderStrategy : cShaderComponentT<cIShaderPreRenderStrategy> :
// cIShaderPreRenderStrategy : cIShaderComponent : cIGZUnknown. The real cIShaderComponent is slots 3-7 (the five
// below); src/sg/SGShaderControllers.h's cIShaderComponent also carries the controllers' slots 8-13, so this interface
// declares the component's five itself on cIGZUnknown (same slots, same order) and cShaderComponentT takes it as is.
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/SGShaderControllers.h" // cShaderComponentT
#include "sg/cDisplayList.h"        // DrawItem
#include "sg/cShader.h"             // ShaderFrame, ShaderKey, cGeometryRenderContext

#include <cstddef>
#include <cstdint>

namespace nGZSceneGraph {

class cDynamicGeometryRect;

// The pre-render strategy interface (iid 0x2ced4fc6, ShaderPass::mStrategy's kIidPartMapper; 0x2ced4fc7 is the dynamic
// rect's own class id, answered uncounted). Slots 3-7 are cIShaderComponent's, 8 and 9 the strategy's.
class cIShaderPreRenderStrategy : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2ced4fc6;
    static constexpr int kSlots = 10;

    virtual void Reset() = 0;                                  // 3
    virtual void SetRegistered(bool on) = 0;                   // 4
    virtual bool IsRegistered() = 0;                           // 5
    virtual uint32_t GetHash() = 0;                            // 6
    virtual bool IsEquivalent(cIGZUnknown *other) = 0;         // 7
    // 8: the frame the pass draws instead of `frame` (the context unused here).
    virtual ShaderFrame *MapFrame(ShaderFrame *frame, cGeometryRenderContext *ctx) = 0;
    // 9: the material variant key the mapped frame draws with, for the frame's key `key`, built in `out`.
    virtual ShaderKey *MapKey(ShaderKey *out, const ShaderKey *key) = 0;
};

class cShaderDynamicRectPreRenderStrategy : public cShaderComponentT<cIShaderPreRenderStrategy> {
public:
    static constexpr uint32_t kClassId = 0x2ced4fc7;

    static constexpr uint32_t kDirectorClassId = 0x6ced5005;

    static cIGZUnknown *__cdecl Create(); // 0xaa8b30 (COM director class 0x6ced5005)
    static uint32_t __cdecl GetClassId(); // 0xaa8b90: kDirectorClassId, the id the director files Create under

    cShaderDynamicRectPreRenderStrategy();           // 0xaa8810 (base 0xaa87f0)
    ~cShaderDynamicRectPreRenderStrategy() noexcept override; // 0xaa88e0 (base 0xaa88d0; deleting 0xaa8970, slot 10)

    bool QueryInterface(uint32_t iid, void **out) override; // 0 (0xaa8c00; the base's 0xaa8bd0)
    // 2: the base's Release (0xaa8c40, through the 5-byte stub 0xaa8c70).
    uint32_t GetHash() override;                                          // 6 (0xaa8ba0)
    bool IsEquivalent(cIGZUnknown *other) override;                       // 7 (0xaa8bb0)
    ShaderFrame *MapFrame(ShaderFrame *frame, cGeometryRenderContext *ctx) override; // 8 (0xaa8990)
    ShaderKey *MapKey(ShaderKey *out, const ShaderKey *key) override;     // 9 (0xaa8ac0)

    cRZAutoRefCount<cDynamicGeometryRect> mGeometry; // +0xc the rect every mapped frame draws
    DrawItem mItem;                                  // +0x10 the mapped frame (MapFrame's answer)
};
static_assert(sizeof(cShaderDynamicRectPreRenderStrategy) == 0x54);
static_assert(offsetof(cShaderDynamicRectPreRenderStrategy, mGeometry) == 0xc);
static_assert(offsetof(cShaderDynamicRectPreRenderStrategy, mItem) == 0x10);

} // namespace nGZSceneGraph
