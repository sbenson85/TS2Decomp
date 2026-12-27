#pragma once
// nTSSG::cObjectShadowQueryFilter (lane 261226h; vtable 0xdb569c, 0xc bytes): the visibility filter of an object's shadow
// view. It lets through only the nodes of one object: those the shadow viewer would draw at all and whose tree, at the
// node or above it, has an object node (cIObject) owned by the simulator object with the filter's id. Made only by the
// COM director's factory (hooked to Create); the other bodies are reached only through our objects.
#include "sg/SGNodeInterfaces.h"

#include <cstdint>

namespace nTSSG {

class cIObjectShadowQueryFilter : public nGZSceneGraph::cIVisibilityQueryFilter {
public:
    static constexpr uint32_t kIid = 0x0a884d22;

    virtual void SetObjectId(int32_t objectId) = 0; // 4
};

class cObjectShadowQueryFilter : public cIObjectShadowQueryFilter {
public:
    static constexpr uint32_t kClassId = 0x8a886a94;
    static constexpr uint32_t kVisibilityFilterIid = 0x8a67504e; // cIVisibilityQueryFilter's
    static cIGZUnknown *__cdecl Create(); // 0x2c0ff0

    cObjectShadowQueryFilter() = default; // 0x2c02e0
    cObjectShadowQueryFilter(const cObjectShadowQueryFilter &) = delete;
    cObjectShadowQueryFilter &operator=(const cObjectShadowQueryFilter &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override;                 // 0: 0x2c10c0
    uint32_t AddRef() override;                                             // 1 (folded 0x148fb0)
    uint32_t Release() override;                                            // 2: 0x2c1170
    bool Accept(nGZSceneGraph::cIBoundedNode *node, void *viewer) override; // 3: 0x2c11b0
    void SetObjectId(int32_t objectId) override { mObjectId = objectId; }   // 4 (folded 0x14a260)
    virtual ~cObjectShadowQueryFilter() = default;                          // 5: 0x2c0a00; deleting 0x2c0be0

private:
    uint32_t mRefCount = 0; // +4
    int32_t mObjectId = -1; // +8: the simulator object's id; -1 matches the id 0xffff only
};
static_assert(sizeof(cObjectShadowQueryFilter) == 0xc, "the size the factory allocates");

} // namespace nTSSG
