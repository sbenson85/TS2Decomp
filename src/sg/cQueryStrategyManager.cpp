// nTSSG::cQueryStrategyManager and its strategies (lane 261123o). See src/sg/cQueryStrategyManager.h.
#include "sg/cQueryStrategyManager.h"

#include "compgeom/CompGeom.h"
#include "game/original.h"
#include "game/vtable.h"
#include "sg/SGLightingReceivers.h" // cIPortalNode
#include "world/WorldHeights.h"     // IsSunkenTile
#include "world/WorldService.h"     // CachedWorldDB
#include "world/WorldTileMath.h"    // PositionToTile, WithTileValue
#include "world/cWorldDB.h"

#include <new>

namespace nTSSG {
namespace {

using nGZSceneGraph::cIBoundedNode;
using nGZSceneGraph::cICompositionTreeNode;

// Composition flags the strategies read (cICompositionTreeNode slots 48 / 49).
constexpr uint32_t kFlagFloor = 0x40000;            // a floor: needs a floor in the world at the hit
constexpr uint32_t kFlagNotSunken = 0x400000;       // needs the hit's tile not sunken (IsTileSunken false)
constexpr uint32_t kFlagsGroundOrFloor = 0x440000;  // the ground-or-hidden strategy's plain case
constexpr uint32_t kFlagShadowHidden = 8;           // flag index: not drawn by the shadow viewer
constexpr uint32_t kFlagPortalHolder = 0xf;         // flag index: the node a portal face is asked of

constexpr uint32_t kIidPortalNode = 0xfa1c39ed;

constexpr int8_t kAllSegments = 0xf;  // a tile's four quadrant segments, the mask the world's floor test takes

// The masks of the manager's strategies (exclude / required / any-of).
constexpr uint32_t kExclude = 0x320104, kExcludeWide = 0x760104;
constexpr uint32_t kHidden = 0x400, kNone = 0;

// The owner a portal face hands out (an nTSSG::cTSObject; slot 138 is cTSObject::vf138 0x5312a0, bit 14 of the
// object's word at +0xb6). Name ours.
class cIPortalOwner : public vtable_detail::Pad<138> {
public:
    virtual bool IsFloorHidden() = 0; // 138
};

// The portal face's virtual base (vbptr at +4, the base's offset in its second entry): where the face is Released.
cIGZUnknown *VirtualBaseOf(void *face)
{
    char *p = static_cast<char *>(face) + 4;
    return reinterpret_cast<cIGZUnknown *>(p + (*reinterpret_cast<int32_t **>(p))[1]);
}

// Whether a tile is sunken, i.e. the level below it is a deck's foundation (worldheights::IsSunkenTile, 0x7e0470).
bool IsTileSunken(const int32_t *tile)
{
    return worldheights::IsSunkenTile(tile);
}

// The world tile of the point at t along the line (the position's tile value first: 0x7ddd30, then 0x7dd9d0).
void TileAt(nTSWorld::WorldTile *tile, nGZCompGeom::cILinear3 *linear, float t)
{
    const nGZCompGeom::Vec3 point = linear->PointAt(t);
    nGZCompGeom::Vec3 position;
    worldmath::WithTileValue(reinterpret_cast<int32_t *>(&position), reinterpret_cast<const int32_t *>(&point));
    worldmath::PositionToTile(&tile->x, &position.x);
}

} // namespace

// ---- cRayQueryNearerStrategy ----

cRayQueryNearerStrategy::cRayQueryNearerStrategy(const uint32_t &exclude, const uint32_t &required,
                                                 const uint32_t &anyOf)
    : mExclude(exclude), mRequired(required), mAnyOf(anyOf)
{
}

cRayQueryNearerStrategy::~cRayQueryNearerStrategy() = default;

bool cRayQueryNearerStrategy::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cRayQueryNearerStrategy::AddRef() { return ++mRefCount; }

uint32_t cRayQueryNearerStrategy::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

bool cRayQueryNearerStrategy::Wants(uint32_t flags) const
{
    if (flags & mExclude) return false;
    if ((flags & mRequired) != mRequired) return false;
    return (flags & mAnyOf) != 0;
}

bool cRayQueryNearerStrategy::Visit(void *context, float *t, cIBoundedNode *node, nGZCompGeom::cILinear3 *linear)
{
    if (!Wants(node->GetFlags())) return false;
    if (!node->FirstHitLinear(t, linear)) return false;
    *static_cast<cIBoundedNode **>(context) = node;
    return true;
}

// ---- cRayQueryWallOrRoofOrVisibleFloorStrategy ----

cRayQueryWallOrRoofOrVisibleFloorStrategy::cRayQueryWallOrRoofOrVisibleFloorStrategy(const uint32_t &exclude,
                                                                                     const uint32_t &required,
                                                                                     const uint32_t &anyOf)
    : cRayQueryNearerStrategy(exclude, required, anyOf)
{
}

bool cRayQueryWallOrRoofOrVisibleFloorStrategy::Visit(void *context, float *t, cIBoundedNode *node,
                                                      nGZCompGeom::cILinear3 *linear)
{
    if (!Wants(node->GetFlags())) return false;
    float hit = *t; // *t is lowered only once the hit passes
    if (!node->FirstHitLinear(&hit, linear)) return false;
    const uint32_t flags = node->GetFlags(); // asked again
    if (flags & kFlagFloor) {
        nTSWorld::WorldTile tile; // the segment byte is not set (the world reads it under the mask given)
        TileAt(&tile, linear, hit);
        nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
        if (!db) return false;
        if (!db->HasFloor(&tile, kAllSegments, true)) return false;
    }
    if (flags & kFlagNotSunken) {
        nTSWorld::WorldTile tile;
        TileAt(&tile, linear, hit);
        if (IsTileSunken(&tile.x)) return false;
    }
    *t = hit;
    *static_cast<cIBoundedNode **>(context) = node;
    return true;
}

// ---- cGroundOrHiddenFloorObjectQueryStrategy ----

cGroundOrHiddenFloorObjectQueryStrategy::cGroundOrHiddenFloorObjectQueryStrategy(const uint32_t &exclude,
                                                                                 const uint32_t &required)
    : mExclude(exclude), mRequired(required)
{
}

cGroundOrHiddenFloorObjectQueryStrategy::~cGroundOrHiddenFloorObjectQueryStrategy() = default;

bool cGroundOrHiddenFloorObjectQueryStrategy::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != cRayQueryNearerStrategy::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGroundOrHiddenFloorObjectQueryStrategy::AddRef() { return ++mRefCount; }

uint32_t cGroundOrHiddenFloorObjectQueryStrategy::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

bool cGroundOrHiddenFloorObjectQueryStrategy::Visit(void *context, float *t, cIBoundedNode *node,
                                                    nGZCompGeom::cILinear3 *linear)
{
    const uint32_t flags = node->GetFlags();
    if (flags & mExclude) return false;
    if ((flags & mRequired) != mRequired) return false;
    if (flags & kFlagsGroundOrFloor) {
        if (!node->FirstHitLinear(t, linear)) return false;
        *static_cast<cIBoundedNode **>(context) = node;
        return true;
    }
    // Otherwise the nearest node up the tree with flag 15 decides, through its portal face's owner.
    cICompositionTreeNode *holder = node;
    while (!holder->TestFlag(kFlagPortalHolder)) {
        holder = holder->GetParent();
        if (!holder) return false;
    }
    void *face = nullptr;
    holder->QueryInterface(kIidPortalNode, &face);
    bool hit = false;
    if (face) {
        auto *portal = static_cast<cIPortalNode *>(face);
        if (portal->GetOwner() && As<cIPortalOwner>(portal->GetOwner())->IsFloorHidden() &&
            node->FirstHitLinear(t, linear)) {
            *static_cast<cIBoundedNode **>(context) = node;
            hit = true;
        }
        VirtualBaseOf(face)->Release();
    }
    return hit;
}

// ---- cShadowViewerFilter ----

cShadowViewerFilter::~cShadowViewerFilter() = default;

bool cShadowViewerFilter::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cShadowViewerFilter::AddRef() { return ++mRefCount; }

uint32_t cShadowViewerFilter::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

bool cShadowViewerFilter::Accept(cIBoundedNode *node, void *) { return !node->TestFlag(kFlagShadowHidden); }

// ---- cQueryStrategyManager ----

cQueryStrategyManager::cQueryStrategyManager()
{
    // In the original's order (the wall-or-roof one sixth, the filter and the ground-or-hidden one last).
    mNearer400.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, kHidden));
    mNearer440000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x440000));
    mNearer400Excluding760104.Assign(new cRayQueryNearerStrategy(kExcludeWide, kHidden, kHidden));
    mNearer4c0000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x4c0000));
    mNearer1440000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x1440000));
    mWallOrRoofOrVisibleFloor.Assign(new cRayQueryWallOrRoofOrVisibleFloorStrategy(kExclude, kHidden, 0x14c0000));
    mNearer5440000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x5440000));
    mNearer4400000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x4400000));
    mNearer5400000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x5400000));
    mNearer20000000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x20000000));
    mNearer80000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x80000));
    mAny800000.Assign(new cRayQueryNearerStrategy(kExclude, kNone, 0x800000));
    mNearer1000000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x1000000));
    mNearer2000000.Assign(new cRayQueryNearerStrategy(kExclude, kHidden, 0x2000000));
    mAny10000000.Assign(new cRayQueryNearerStrategy(kExclude, kNone, 0x10000000));
    mAny80000.Assign(new cRayQueryNearerStrategy(kExclude, kNone, 0x80000));
    mShadowViewerFilter.Assign(new cShadowViewerFilter);
    mGroundOrHiddenFloorObject.Assign(new cGroundOrHiddenFloorObjectQueryStrategy(kExclude, kHidden));
}

cQueryStrategyManager::~cQueryStrategyManager() noexcept = default;

cQueryStrategyManager *__cdecl cQueryStrategyManager::Create() { return new cQueryStrategyManager; }

cQueryStrategyManager *__fastcall cQueryStrategyManagerAdapters::Construct(void *memory, void *)
{
    return new (memory) cQueryStrategyManager;
}

bool cQueryStrategyManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cQueryStrategyManager::AddRef() { return ++mRefCount; }

uint32_t cQueryStrategyManager::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer400() { return mNearer400.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetWallOrRoofOrVisibleFloor()
{
    return mWallOrRoofOrVisibleFloor.Get();
}
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer440000() { return mNearer440000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer400Excluding760104()
{
    return mNearer400Excluding760104.Get();
}
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer4c0000() { return mNearer4c0000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer1440000() { return mNearer1440000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer5440000() { return mNearer5440000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetGroundOrHiddenFloorObject()
{
    return mGroundOrHiddenFloorObject.Get();
}
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer4400000() { return mNearer4400000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer5400000() { return mNearer5400000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer20000000() { return mNearer20000000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer80000() { return mNearer80000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetAny800000() { return mAny800000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer1000000() { return mNearer1000000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetNearer2000000() { return mNearer2000000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetAny10000000() { return mAny10000000.Get(); }
cINearerIntersectionQueryStrategy *cQueryStrategyManager::GetAny80000() { return mAny80000.Get(); }
cIVisibilityQueryFilter *cQueryStrategyManager::GetShadowViewerFilter() { return mShadowViewerFilter.Get(); }

} // namespace nTSSG
