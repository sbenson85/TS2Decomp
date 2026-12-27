// nGZSceneGraph::cQueryAnyStrategy (lane 261226h): see cQueryAnyStrategy.h.
#include "sg/cQueryAnyStrategy.h"

namespace nGZSceneGraph {

// The compiler makes the constructor (0xac6940) and the destructor (0xac6960).
cIGZUnknown *__cdecl cQueryAnyStrategy::Create() { return new cQueryAnyStrategy; }

bool cQueryAnyStrategy::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIid && iid != kIntersectionStrategyIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cQueryAnyStrategy::AddRef() { return ++mRefCount; }

uint32_t cQueryAnyStrategy::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

uint32_t cQueryAnyStrategy::VisitShape(cIBoundedNode *node, nGZCompGeom::cIBound *shape, const AffineTransform3 *shapeFrame)
{
    if (!node->IntersectsBound(shape, shapeFrame)) return 0;
    mFound = true;
    return 1;
}

uint32_t cQueryAnyStrategy::VisitLinear(cIBoundedNode *node, nGZCompGeom::cILinear3 *linear)
{
    if (!node->IntersectsLinear(linear)) return 0;
    mFound = true;
    return 1;
}

void cQueryAnyStrategy::Reset() { mFound = false; }

bool cQueryAnyStrategy::TakeFound()
{
    const bool found = mFound;
    mFound = false;
    return found;
}

bool cQueryAnyStrategy::IsFound() { return mFound; }

} // namespace nGZSceneGraph
