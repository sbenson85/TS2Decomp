// nTSSG::cObjectShadowQueryFilter (lane 261226h): see cObjectShadowQueryFilter.h.
#include "sg/cObjectShadowQueryFilter.h"

#include "ifaces/cTSObject.h"
#include "sg/cObject.h"

#include <utility>

namespace nTSSG {
namespace {
constexpr uint32_t kFlagShadowHidden = 8; // flag index: not drawn by the shadow viewer (cShadowViewerFilter's test)

// A counted cIObject. (cRZAutoRefCount cannot hold one: the count is the virtual base's, one of its two cIGZUnknowns.)
class ObjectNodeRef {
public:
    ObjectNodeRef() = default;
    ObjectNodeRef(const ObjectNodeRef &) = delete;
    ObjectNodeRef &operator=(const ObjectNodeRef &) = delete;
    ~ObjectNodeRef() { Reset(); }

    // Whether the node is an object node, held in place of the last one if so.
    bool Query(nGZSceneGraph::cICompositionTreeNode *node)
    {
        Reset();
        void *object = nullptr;
        if (!node->QueryInterface(cIObject::kIid, &object)) return false;
        mObject = static_cast<cIObject *>(object);
        return true;
    }
    cIObject *operator->() const { return mObject; }

private:
    void Reset()
    {
        if (cIObject *const old = std::exchange(mObject, nullptr)) static_cast<cIEdithObjectAggregate *>(old)->Release();
    }

    cIObject *mObject = nullptr;
};
} // namespace

// The compiler makes the constructor (0x2c02e0) and the destructor (0x2c0a00).
cIGZUnknown *__cdecl cObjectShadowQueryFilter::Create() { return new cObjectShadowQueryFilter; }

bool cObjectShadowQueryFilter::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIid && iid != kVisibilityFilterIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cObjectShadowQueryFilter::AddRef() { return ++mRefCount; }

uint32_t cObjectShadowQueryFilter::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

bool cObjectShadowQueryFilter::Accept(nGZSceneGraph::cIBoundedNode *node, void *)
{
    if (node->TestFlag(kFlagShadowHidden)) return false;
    ObjectNodeRef object;
    for (nGZSceneGraph::cICompositionTreeNode *at = node; at; at = at->GetParent()) {
        if (!object.Query(at)) continue;
        ifaces::cTSObject *const owner = object->GetOwner();
        // The id is taken as a signed word here.
        if (owner && static_cast<int16_t>(owner->GetObjectId()) == mObjectId) return true;
    }
    return false;
}

} // namespace nTSSG
