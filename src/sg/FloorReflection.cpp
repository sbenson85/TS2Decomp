#include "sg/FloorReflection.h"

#include "compgeom/Rigid.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/SGLightingReceivers.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cFloor.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cSceneManager.h"
#include "world/WorldService.h"

#include <new>

namespace nTSSG {

namespace {

// The reflecting floor plane's normal.
const auto &sFloorNormal = ts2_rva_100c870;

// The tile in the middle of the lot, on `level`.
nTSWorld::WorldTile MiddleTile(nTSWorld::cIWorldDB *world, int32_t level)
{
    const float middleX = (world->GetMaxXF() + world->GetMinXF()) * 0.5f;
    const float middleY = (world->GetMaxYF() + world->GetMinYF()) * 0.5f;
    return {static_cast<int32_t>(middleX), static_cast<int32_t>(middleY), level};
}

} // namespace

bool cFloorReflectionVisibilityQueryFilter::QueryInterface(uint32_t iid, void **out)
{
    if (!out || iid != kQueryIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cFloorReflectionVisibilityQueryFilter::Release()
{
    const uint32_t count = --mRefCount;
    if (count == 0) delete this;
    return count;
}

bool cFloorReflectionVisibilityQueryFilter::Accept(nGZSceneGraph::cIBoundedNode *node, void *)
{
    const nGZSceneGraph::cRigidTransform transform = node->GetWorldTransform();
    const float z = transform.Translation()[2];
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::WorldTile tile = MiddleTile(world, mLevel);
    const float bottom = world->GetElevation(&tile);
    float top = 100000.0f; // the top level has nothing above it
    if (mLevel < world->GetMaxLevel()) {
        tile.level = mLevel + 1;
        top = world->GetElevation(&tile);
    }
    return z >= bottom && top > z;
}

cFloorReflectionVisibilityQueryFilter *__fastcall cFloorReflectionVisibilityQueryFilterAdapters::Construct(
    void *self, void *, int32_t level)
{
    return new (self) cFloorReflectionVisibilityQueryFilter(level);
}
bool __fastcall cFloorReflectionVisibilityQueryFilterAdapters::QueryInterface(
    cFloorReflectionVisibilityQueryFilter *self, void *, uint32_t iid, void **out)
{
    return self->cFloorReflectionVisibilityQueryFilter::QueryInterface(iid, out);
}
uint32_t __fastcall cFloorReflectionVisibilityQueryFilterAdapters::Release(cFloorReflectionVisibilityQueryFilter *self,
                                                                           void *)
{
    return self->cFloorReflectionVisibilityQueryFilter::Release();
}
bool __fastcall cFloorReflectionVisibilityQueryFilterAdapters::Accept(cFloorReflectionVisibilityQueryFilter *self,
                                                                      void *, nGZSceneGraph::cIBoundedNode *node,
                                                                      void *viewer)
{
    return self->cFloorReflectionVisibilityQueryFilter::Accept(node, viewer);
}

__declspec(noinline) void __cdecl SetUpReflectionCamera(cIFloor *floor) // noinline: a test seam, the attach test stands in for it
{
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> node;
    node = floor->GetReflectionCamera();
    // ORIGINAL-BUG: the camera is used without a null check (AttachReflectionCamera checks only afterwards).
    auto *const camera = static_cast<nGZSceneGraph::cIViewerRefNodeBase *>(node.Get());
    camera->SetBoundFlag(true);
    const int32_t level = floor->GetLevel();
    camera->SetVisibilityFilter(static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(
        new cFloorReflectionVisibilityQueryFilter(level)));

    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const nTSWorld::WorldTile tile = MiddleTile(world, level);
    const float elevation = world->GetElevation(&tile);

    nGZSceneGraph::cICompositionTreeNode *const floorNode = floor->GetNode();
    if (!floorNode) return;
    cIGZUnknown *const shape = nGZSceneGraph::ShapeRefOfNodeOrSubtree(floorNode);
    if (!shape) return;
    const float point[3] = {0.0f, 0.0f, elevation};
    const float plane[4] = {sFloorNormal[0], sFloorNormal[1], sFloorNormal[2],
                            -static_cast<float>(nGZCompGeom::Dot87(sFloorNormal, point))};
    camera->SetBoundAndPlane(static_cast<nGZSceneGraph::cIBoundedNode *>(shape), plane, 5);
    camera->SetRenderType(2);
}

void __cdecl AttachReflectionCamera(cIFloor *floor)
{
    SetUpReflectionCamera(floor);
    cISceneManager *const scenes =
        static_cast<cITSSGSystemSceneManager *>(GetCachedStateService())->GetSceneManager();
    nGZSceneGraph::cISceneNode *const scene = scenes->GetScene();
    if (!scene) return;
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> camera;
    camera = floor->GetReflectionCamera();
    if (!camera) return;
    scene->AddChild(camera.Get());
    nGZSceneGraph::SetNodeTag(camera.Get(), "@@ReflectionCamera@@");
}

void __cdecl DetachReflectionCamera(cIFloor *floor)
{
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> camera;
    camera = floor->GetReflectionCamera();
    if (!camera) return;
    if (nGZSceneGraph::cICompositionTreeNode *const parent = camera->GetParent()) parent->RemoveChild(camera.Get());
}

} // namespace nTSSG
