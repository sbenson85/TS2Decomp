// nTSSG::cFenceDataExtension (lane 261211t, world-lot WL-F2b). Layout: src/sg/cFenceDataExtension.h.
#include "sg/cFenceDataExtension.h"

#include <cstddef>

namespace nTSSG {

static_assert(sizeof(cFenceDataExtension) == cFenceDataExtension::kSize, "cFenceDataExtension size");
static_assert(offsetof(cFenceDataExtension, mSegment) == 0x1c, "cFenceDataExtension::mSegment");
static_assert(offsetof(cFenceDataExtension, mNode) == 0x34, "cFenceDataExtension::mNode");

bool cFenceDataExtension::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) {
        return false;
    }
    if (iid != cIFenceDataExtension::kIid) {
        return cExtension::QueryInterface(iid, out);
    }
    *out = static_cast<cIFenceDataExtension *>(this);
    AddRef();
    return true;
}

uint32_t cFenceDataExtension::AddRef() { return cExtension::AddRef(); }

uint32_t cFenceDataExtension::Release() { return cExtension::Release(); }

nGZSceneGraph::cIExtension *cFenceDataExtension::AsExtension() { return this; }

nGZSceneGraph::cIObjectGraphNode *cFenceDataExtension::GetData(FloorEdge *segment)
{
    *segment = mSegment;
    return mNode;
}

void cFenceDataExtension::SetData(const FloorEdge &segment, nGZSceneGraph::cIObjectGraphNode *node)
{
    mSegment = segment;
    mNode = node;
}

nGZSceneGraph::cIExtension *cFenceDataExtension::Clone() { return nullptr; }

bool cFenceDataExtension::IsKindOf(uint32_t iid)
{
    return iid == cIFenceDataExtension::kIid || cExtension::IsKindOf(iid);
}

bool cFenceDataExtension::IsPersistent() { return false; }

const char *cFenceDataExtension::GetTypeName() { return "fencedata"; }

} // namespace nTSSG
