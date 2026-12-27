// nTSSG::cCurvedPoolManager (lane 261207b): see the header.
#include "sg/cCurvedPoolManager.h"
#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "misc/Quaternion.h"
#include "misc/UtilitiesC.h"        // MessageIdSet
#include "misc/UtilitiesE.h"        // GetCachedQueriedObject
#include "rz/MiscHelpersB.h"        // MessageIdSet
#include "rz/RZStringSearch.h"      // FindNoCase
#include "rz/StaticGetters.h"       // GZCOM, GetWallPartitions
#include "sg/SGLightingReceivers.h" // cITSSGSystemSceneManager
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"     // GetCachedStateService, GetCachedSceneManager
#include "sg/cGeometryNode.h"
#include "sg/cLightMapManager.h"    // cILightMapManager, WallKey
#include "sg/cMaterialManager.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cWallManager.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "world/WorldMessageData.h" // cWallPatternChange
#include "world/WorldService.h"     // CachedWorldDB
#include "world/WorldTileMath.h"    // TileToFloats, WithGroundHeight
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cstring>
#include <new>

namespace nTSSG {

static_assert(sizeof(cCurvedPoolManager) == cCurvedPoolManager::kSize, "manager size");
static_assert(offsetof(cCurvedPoolManager, mMessageIds) == 0x0c, "mMessageIds");
static_assert(offsetof(cCurvedPoolManager, mRefCount) == 0x18, "mRefCount");
static_assert(offsetof(cCurvedPoolManager, mShapeRef) == 0x1c, "mShapeRef");
static_assert(offsetof(cCurvedPoolManager, mShape) == 0x28, "mShape");
static_assert(offsetof(cCurvedPoolManager, mWalls) == 0x2c, "mWalls");
static_assert(offsetof(cCurvedPoolManager, mPoolByWall) == 0x34, "mPoolByWall");
static_assert(offsetof(cCurvedPoolManager, mPendingPatterns) == 0x3c, "mPendingPatterns");
static_assert(offsetof(cCurvedPoolManager, mPendingMaskFlags) == 0x44, "mPendingMaskFlags");
static_assert(offsetof(cCurvedPoolManager, mSubsetMaterials) == 0x4c, "mSubsetMaterials");
static_assert(offsetof(cCurvedPoolManager, mPools) == 0x54, "mPools");
static_assert(offsetof(cCurvedPoolManager, mDirty) == 0x5c, "mDirty");
static_assert(sizeof(WallSegment) == sizeof(WallKey), "a wall's light key is its segment");
static_assert(sizeof(cCurvedPoolDataExtension) == 0x40, "cCurvedPoolDataExtension size (new 0x40 in 0x32ae20)");
static_assert(offsetof(cCurvedPoolDataExtension, mSegment) == 0x1c, "cCurvedPoolDataExtension segment");
static_assert(offsetof(cCurvedPoolDataExtension, mNode) == 0x34, "cCurvedPoolDataExtension node");

bool cCurvedPoolDataExtension::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cICurvedPoolWall::kIid) {
        *out = static_cast<cICurvedPoolWall *>(this);
        AddRef();
        return true;
    }
    return cExtension::QueryInterface(iid, out);
}

nGZSceneGraph::cICompositionTreeNode *cCurvedPoolDataExtension::GetWall(WallSegment *segment)
{
    *segment = mSegment;
    return mNode;
}

void cCurvedPoolDataExtension::SetWall(const WallSegment &segment, nGZSceneGraph::cICompositionTreeNode *node)
{
    mSegment = segment;
    mNode = node;
}

nGZSceneGraph::cIExtension *cCurvedPoolDataExtension::Clone() { return nullptr; }

bool cCurvedPoolDataExtension::IsKindOf(uint32_t iid)
{
    return iid == cICurvedPoolWall::kIid || cExtension::IsKindOf(iid);
}

bool cCurvedPoolDataExtension::IsPersistent() { return false; }

const char *cCurvedPoolDataExtension::GetTypeName() { return "CurvedPooldata"; }

namespace {
constexpr uint32_t kGZUnknownIid = 1; // cIGZUnknown's
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
// The display-list flag kCull (cDisplayListSubsets.cpp): subsets outside the frustum are skipped.
constexpr uint16_t kCullSubsetsFlag = 0x80;
constexpr int32_t kSceneFrame = -1;
constexpr const char *kMaskMaterial = "wallSolid_mask";

// AddSource takes the base interface's pointer-sized source: for this node, the pool id itself.
void *PoolSource(int32_t id) { return std::bit_cast<void *>(id); }

cIWallManager *WallPatterns()
{
    return static_cast<cIWallManager *>(As<nTSSG::cITSSGSystem>(GetCachedStateService())->GetWallManager());
}

// The material manager's name for the pattern's material on this mask.
const char *MaskMaterialName(cIWallManager *walls, const char *const *patternId, bool maskFlag, int32_t atlas)
{
    const char *const pattern = walls->PatternMaterialName(patternId);
    const uint32_t index = walls->BuildWallMaterial(pattern, kMaskMaterial, maskFlag, atlas, true, true);
    return static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject())
        ->GetInfo(static_cast<int32_t>(index))
        .name;
}
} // namespace

cCurvedPoolManager::cCurvedPoolManager()
{
    mMessageIds.insert(kPoolAddedMessage);
    mMessageIds.insert(kPoolRemovedMessage);
    mMessageIds.insert(kWallPatternMessage);
}

// The containers in reverse, the shape, the pool node, the geometry face and the shape ref node released, then the set.
cCurvedPoolManager::~cCurvedPoolManager() noexcept = default;

cCurvedPoolManager *__cdecl cCurvedPoolManager::Create() { return new cCurvedPoolManager; }

cCurvedPoolManager *__fastcall cCurvedPoolManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cCurvedPoolManager;
}

// ---- cIGZUnknown ----

bool cCurvedPoolManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kGZUnknownIid || iid == cICurvedPoolManager::kIid) {
        *out = static_cast<cICurvedPoolManager *>(this);
    } else if (iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cCurvedPoolManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// ---- cICurvedPoolManager ----

bool cCurvedPoolManager::Init()
{
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    mInitialised = true;
    return true;
}

bool cCurvedPoolManager::Shutdown()
{
    if (mInitialised) {
        cIGZMessageTarget2 *const target = this;
        mMessageIds.RemoveNotifications(target, nullptr);
        mInitialised = false;
    }
    return true;
}

void cCurvedPoolManager::Clear()
{
    auto *const system = static_cast<cITSSGSystemSceneManager *>(GetCachedStateService());
    if (auto *const scene = system->GetSceneManager()) {
        if (scene->FirstFrame() == kSceneFrame) scene->RemoveNodeFromFrame(mShapeRef.Get(), kSceneFrame);
    }
    mWalls.clear();
    mPoolByWall.clear();
    mPendingPatterns.clear();
    mSubsetMaterials.clear();
    mShapeRef = nullptr;
    mGeometry = nullptr;
    mNode = nullptr;
    mShape = nullptr;
    mDirty = false;
}

void cCurvedPoolManager::Update()
{
    if (mDirty) {
        if (mGeometry) {
            mGeometry->Rebuild();
            ApplyMaterials();
        }
        mDirty = false;
    }
    if (!mPendingPatterns.empty()) {
        cIWallManager *const walls = WallPatterns();
        for (const auto &[segment, patternId] : mPendingPatterns) {
            GZServiceString subset;
            if (!mNode->FindSegmentName(segment, &subset)) continue;
            WallKey key;
            std::memcpy(&key, &segment, sizeof key);
            float uv0[2];
            float uv1[2];
            uint32_t atlas = 0;
            static_cast<cILightMapManager *>(As<nTSSG::cITSSGSystem>(GetCachedStateService())->GetLightMapManager())
                ->GetWallUV(&key, uv0, uv1, &atlas);
            const char *const material = MaskMaterialName(walls, &patternId, false, static_cast<int32_t>(atlas));
            mShape->BindMaterial(material, subset.c_str());
            mSubsetMaterials[cRZString(subset.c_str())] = material;
        }
        mPendingPatterns.clear();
    }
    // ORIGINAL-BUG: Clear keeps the waiting mask flags and drops the pool node, so an Update before the next Load calls
    // through a null mNode (the original does too; the tests do not run Update in that state).
    if (!mPendingMaskFlags.empty()) {
        cIWallManager *const walls = WallPatterns();
        for (const auto &[segment, flag] : mPendingMaskFlags) {
            GZServiceString subset;
            if (!mNode->FindSegmentName(segment, &subset)) continue;
            const nTSWorld::WorldName pattern =
                static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions())->GetWallRecord(&segment);
            mShape->BindMaterial(MaskMaterialName(walls, &pattern.text, flag, 0), subset.c_str());
        }
        mPendingMaskFlags.clear();
    }
}

void cCurvedPoolManager::Load()
{
    if (static_cast<cISceneManager *>(GetCachedSceneManager())->FirstFrame() < 0 && !mShapeRef) CreateScene();
}

void cCurvedPoolManager::CreateScene()
{
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, mShapeRef.AsPPVoid());
    GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, mShape.AsPPVoid());
    mShapeRef->AddShape(mShape.Get());
    if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
        scene->AddNodeToFrame(mShapeRef.Get(), kSceneFrame);
    }
    mShapeRef->SetShapeFlags(kCullSubsetsFlag);
    GZCOM()->GetClassObject(cCurvedPoolGeometryNode::kTypeId, cICurvedPoolGeometryNode::kIid, mNode.AsPPVoid());
    mGeometry = nullptr;
    // The result is not checked: the pool node always answers.
    mNode->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, mGeometry.AsPPVoid());
    mShape->AddPart(mGeometry.Get(), 0);
}

void cCurvedPoolManager::LoadPools()
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world) return;
    auto *const queries = As<cIWorldCurvedPoolQueries>(world->GetCurvedPools());
    if (!queries) return;
    CurvedPoolIds ids;
    queries->ListPools(&ids);
    for (const int32_t id : ids) {
        mNode->AddSource(PoolSource(id));
        CreateWall(id);
        mPools.insert(id);
    }
    if (!mPools.empty()) mDirty = true;
}

bool cCurvedPoolManager::SetWallPattern(const uint32_t *patternId, const WallSegment *segment)
{
    // Curved pool walls are the ones below level 0.
    if (segment->from.level < 0 && mPoolByWall.count(*segment))
        mPendingPatterns[*segment] = std::bit_cast<const char *>(*patternId);
    return true;
}

bool cCurvedPoolManager::SetWallMaskFlag(const WallSegment *segment, bool flag)
{
    if (segment->from.level < 0 && mPoolByWall.count(*segment)) mPendingMaskFlags[*segment] = flag;
    return true;
}

// ---- cIGZMessageTarget2 ----

bool cCurvedPoolManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid());
    if (!data) return false;
    // Narrowing (tests): with no pool node (before Load, or after Clear until the next Load) an added or removed pool
    // crashes the original, which calls through the null node.
    switch (data->GetType()) {
    case kWallPatternMessage: {
        cRZAutoRefCount<cIGZUnknown> change;
        data->GetIGZUnknown()->QueryInterface(nTSWorld::cWallPatternChange::kIid, change.AsPPVoid());
        // The result is not checked: the message always carries a wall pattern change.
        const auto *const fields = reinterpret_cast<const nTSWorld::cWallPatternChange *>(change.Get());
        SetWallPattern(&fields->mPatternId, &fields->mSegment);
        break;
    }
    case kPoolAddedMessage:
        if (data->HasData1()) {
            const int32_t id = static_cast<int32_t>(data->GetData1());
            mNode->AddSource(PoolSource(id));
            CreateWall(id);
            mPools.insert(id);
            mDirty = true;
        }
        break;
    case kPoolRemovedMessage:
        if (data->HasData1()) {
            const int32_t id = static_cast<int32_t>(data->GetData1());
            GeometrySubsetNames names;
            if (mNode->ListSubsetNames(id, &names)) {
                for (const GeometrySubsetName &entry : names) mSubsetMaterials.erase(cRZString(entry.mName.c_str()));
            }
            mNode->RemoveSource(id);
            RemoveWall(id);
            mDirty = true; // the id stays in mPools
        }
        break;
    }
    return false;
}

// ---- helpers ----

void cCurvedPoolManager::ApplyMaterials()
{
    // ORIGINAL-BUG: the list is not emptied between pools, so each pool binds again every entry the earlier ones listed.
    GeometrySubsetNames names;
    for (const int32_t id : mPools) {
        if (!mNode->ListSubsetNames(id, &names)) continue;
        for (const GeometrySubsetName &entry : names) {
            const char *const subset = entry.mName.c_str();
            const char *material = entry.mMaterial.c_str();
            const auto bound = mSubsetMaterials.find(cRZString(subset));
            if (bound != mSubsetMaterials.end()) material = bound->second.ToChar();
            mShape->BindMaterial(material, subset);
            mShape->AddRenderGroup("Practical", subset);
            mShape->AddRenderGroup("Props", subset);
            if (!rztext::FindNoCase(material, "wall") && !rztext::FindNoCase(material, "stencil")) {
                mShape->AddRenderGroup("Ground", subset);
                mShape->AddRenderGroup("GroundNoCanvas", subset);
                mShape->AddRenderGroup("Floors", subset);
            }
        }
    }
}

bool cCurvedPoolManager::RemoveWall(int32_t id)
{
    const auto found = mWalls.find(id);
    if (found == mWalls.end()) return false;
    const cRZAutoRefCount<cICurvedPoolWall> wall = found->second;
    WallSegment segment;
    nGZSceneGraph::cICompositionTreeNode *const node = wall->GetWall(&segment);
    if (!node) return false;
    mShapeRef->RemoveChild(node);
    mWalls.erase(found);
    return true;
}

void cCurvedPoolManager::CreateWall(int32_t id)
{
    constexpr uint32_t kBoundNodeClass = 0x5d3a239c;
    constexpr uint32_t kBoundShapeIid = 0xfcfe5320;
    constexpr uint32_t kNodeFlag = 0x13;
    constexpr float kHalfPi = 1.5707964f;

    cRZAutoRefCount<nGZSceneGraph::cIExplicitBoundNode> node;
    GZCOM()->GetClassObject(kBoundNodeClass, nGZSceneGraph::cIExplicitBoundNode::kIid, node.AsPPVoid());
    node->SetFlag(kNodeFlag, true);

    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const CurvedPoolRecord *const pool =
        As<cIWorldCurvedPoolQueries>(world->GetCurvedPools())->GetPool(id);

    WallSegment segment{{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}};
    nGZSceneGraph::cIShape *rawShape = nullptr;
    mNode->GetWallSegment(id, &segment, &rawShape);
    cRZAutoRefCount<nGZSceneGraph::cIShape> shape;
    *shape.AsPPVoid() = rawShape;
    if (!shape) return;

    mPoolByWall[segment] = id;

    nGZSceneGraph::cShapeLodInfo info{};
    shape->GetRenderInfo(&info);
    if (info.mTransformCount != 0) return;

    cRZAutoRefCount<nGZCompGeom::cIShape> box;
    if (info.mPartBounds && info.mPartBounds[0]) info.mPartBounds[0]->QueryInterface(kBoundShapeIid, box.AsPPVoid());
    if (!box) return;

    node->SetShape(box.Get());

    float tilePos[3];
    worldmath::TileToFloats(tilePos, pool->mTile);
    float position[3];
    worldmath::WithGroundHeight(position, tilePos);

    const int32_t turns = (static_cast<int32_t>(pool->mDirection) + 6) % 8;
    const float angle = static_cast<float>(turns) * kHalfPi * 0.5f;
    // Unit-Z axis read-only in FromAxisHalfAngle (matches the original's .rdata (0,0,1) vector).
    const float axis[3] = {0.0f, 0.0f, 1.0f};
    const math::Quaternion rotation = math::Quaternion::FromAxisHalfAngle(axis, static_cast<double>(angle * 0.5f));

    node->SetTranslation(position);
    node->SetRotation(reinterpret_cast<const float *>(&rotation));

    auto *const made = new cCurvedPoolDataExtension;
    const cRZAutoRefCount<cICurvedPoolWall> extension(made);
    node->AddExtension(extension->AsExtension());
    extension->SetWall(segment, node.Get());
    static_cast<cISceneManager *>(GetCachedSceneManager())->AddChildNode(mShapeRef.Get(), node.Get());
    mWalls[id] = extension;
}

void __fastcall cCurvedPoolManagerAdapters::CreateWall(cCurvedPoolManager *self, void *, int32_t id)
{
    [[msvc::forceinline_calls]] self->cCurvedPoolManager::CreateWall(id);
}

} // namespace nTSSG
