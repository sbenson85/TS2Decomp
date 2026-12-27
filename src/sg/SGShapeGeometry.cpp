#include "sg/SGShapeGeometry.h"
#include "sg/cGeometryNode.h"

#include <cstddef>

namespace nGZSceneGraph {

void *cGeometryNodeSecondary8::VirtualBaseOfResource()
{
    static_assert(offsetof(cGeometryNodeSecondary8, mResource) == 0x3c, "cGeometryNodeSecondary8 resource offset");
    return mResource.VirtualBaseIfObject();
}

cIGeometryNode *cShapeIShapeSubobject::FirstPartObject()
{
    static_assert(offsetof(cShapeIShapeSubobject, mPartsBegin) == 0x20, "cShapeIShapeSubobject begin offset");
    static_assert(offsetof(cShapeIShapeSubobject, mPartsEnd) == 0x24, "cShapeIShapeSubobject end offset");
    if (mPartsBegin == mPartsEnd) return nullptr;
    return mPartsBegin->mObject;
}

void *cShapeIShapeSubobject::QueryPair(void *out, uint32_t arg)
{
    cIGeometryNode *const target = mPartsBegin->mObject;
    // Both calls use the same target and argument; the first result is kept while the second call is made.
    const char *const first = target->GetNameA(arg);
    const char *const second = target->GetNameB(arg);
    auto *const result = static_cast<const char **>(out);
    result[0] = first;
    result[1] = second;
    return out;
}

} // namespace nGZSceneGraph
