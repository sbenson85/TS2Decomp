#pragma once
#include "sg/SGResourceHelpers.h"

#include <cstdint>

// Bodies of the cShape resource (SHPE) and one cSGResource thunk of the geometry node (GMND). `this` in each class is
// the subobject the vtable slot is reached through. RVAs are 1.18.0.187. cGeometryNode's own slots are members of that
// class (sg/cGeometryNode.h); their hooks are rows of this group's table.
//
// cShape layout (object offsets): the cIShape subobject is at +0x2c (vtable 0xe6f54c, 62 slots). Its +0x20 is
// the begin pointer of a record vector (records are 0x20 bytes, the dword at +4 is the record's field) and +0x24
// its end. A record's +4 is the target object for QueryPair, whose slots 47 and 48 are called.
namespace nGZSceneGraph {

class cIGeometryNode;

// The secondary subobject at object +0x08 (7-slot vtable 0xe6994c).
class cGeometryNodeSecondary8 {
public:
    // 0xa431c0 (8 bytes: `add ecx,0x3c; jmp 0xa3c750`): VirtualBaseIfObject of the cSGResource secondary subobject at
    // this + 0x3c.
    void *VirtualBaseOfResource();

private:
    uint8_t mToResource[0x3c]; // +0x00..+0x3b: displacement to cSGResource secondary subobject (+0x44 on node)
    SGResourceHelpers::cSGSecondary mResource;
};

struct cShapePartHead {
    int32_t mLod;
    cIGeometryNode *mObject;
    uint8_t mRest[0x18];
};
static_assert(sizeof(cShapePartHead) == 0x20, "cShapePartHead size");

// The cIShape subobject of nGZSceneGraph::cShape at object +0x2c (vtable 0xe6f54c).
class cShapeIShapeSubobject {
public:
    // 0xa5d420 (no arguments, 15 bytes): the first part's object (its record's +4), or null without parts.
    cIGeometryNode *FirstPartObject();
    // 0xa5e170 (`ret 8`, 54 bytes): the record at this +0x20 gives a target (its +4); out[0] = target slot 47 (arg),
    // out[1] = target slot 48 (arg). Returns out (the hidden result pointer, a1).
    void *QueryPair(void *out, uint32_t arg);

private:
    uint8_t mPadding[0x20];
    const cShapePartHead *mPartsBegin;
    const cShapePartHead *mPartsEnd;
};

} // namespace nGZSceneGraph
