// nTSSG::cRoofManager (lane 261208x): see the header.
#include "sg/cRoofManager.h"

#include "game/vtable.h" // As
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSWeatherInfo.h"
#include "rz/MiscHelpersB.h"     // MessageIdSet
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM, AcquireWorldDBRef
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "misc/UtilitiesE.h"     // GetCachedQueriedObject
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h" // GetCachedSceneManager
#include "sg/SquareSnowRoofTypes.h"
#include "sg/cDiagonalGableRoof.h"
#include "sg/cHalfGableRoof.h"
#include "sg/cHippedRoof.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cPagodaGableRoof.h"
#include "sg/cRoundRoof.h"
#include "sg/cSceneManager.h"
#include "sg/cShapeRefNode.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldMessageData.h"
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"

#include <new>

namespace nTSSG {

static_assert(sizeof(cRoofManager) == cRoofManager::kSize, "roof manager size");
static_assert(offsetof(cRoofManager, mRefCount) == 0x08, "mRefCount");
static_assert(offsetof(cRoofManager, mMessageIds) == 0x0c, "mMessageIds");
static_assert(offsetof(cRoofManager, mRoofs) == 0x14, "mRoofs");
static_assert(offsetof(cRoofManager, mShapeRefs) == 0x34, "mShapeRefs");
static_assert(offsetof(cRoofManager, mFrameNodes) == 0x48, "mFrameNodes");
static_assert(offsetof(cRoofManager, mNoise) == 0x5c, "mNoise");
static_assert(offsetof(cRoofManager, mWorldRoof) == 0x60, "mWorldRoof");
static_assert(offsetof(cRoofManager, mMinLevel) == 0x64, "mMinLevel");
static_assert(offsetof(cRoofManager, mRoofsChanged) == 0x68, "mRoofsChanged");

namespace {
using nTSWorld::tRoofCorner;

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kPerlinNoiseClass = 0x9d332114;
constexpr uint32_t kFrameNodeClass = 0xfc700d40;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kTreeFlag10 = 10;
// Marks roofs, set on a level's tree once its shape ref node is added (0x312ae0): the ray query strategies that look for
// roofs (cQueryStrategyManager.cpp, masks with 1 << 0x18) and the pool reflection's filter (cPoolManager.cpp) read it.
constexpr uint32_t kRoofNodeFlag = 0x18;

// The world database asked for afresh and let go at the end of the call (0x312ae0, 0x313130 and 0x3139e0 do not use
// the cached one).
struct WorldRef : ScopedRef {
    WorldRef() { AcquireWorldDBRef(this); }
    ~WorldRef() { ReleaseObject(); }
    WorldRef(const WorldRef &) = delete;
    WorldRef &operator=(const WorldRef &) = delete;
    nTSWorld::cIWorldDB *operator->() const { return static_cast<nTSWorld::cIWorldDB *>(mObject); }
};

cISceneManager *SceneManager()
{
    return static_cast<cISceneManager *>(GetCachedSceneManager());
}

cISGRoof *MakeRoof(uint32_t id, const tRoofCorner *a, const tRoofCorner *b, int32_t type)
{
    switch (type) {
    case 1: return new cHalfGableRoof(id, *a, *b, 1, 1);
    case 2: return new cHalfHippedRoof(id, *a, *b, 1);
    case 3: return new cTallGableRoof(id, *a, *b, 1);
    case 4: return new cGableRoof(id, *a, *b, 1, 4);
    case 5: return new cHippedRoof(id, *a, *b, 1, 5);
    case 6: return new cMansardRoof(id, *a, *b, 1);
    case 7: return new cConicalRoof(id, *a, *b, 1);
    case 8: return new cDomeRoof(id, *a, *b, 1);
    case 9: return new cOctogonalRoof(id, *a, *b, 1, 9);
    case 10: return new cDiagonalGableRoof(id, *a, *b, 1, 10);
    case 11: return new cDiagonalTallGableRoof(id, *a, *b, 1);
    case 12: return new cDiagonalHippedRoof(id, *a, *b, 1, 12);
    case 13: return new cDiagonalHalfGableRoof(id, *a, *b, 1, 13);
    case 14: return new cDiagonalHalfHippedRoof(id, *a, *b, 1);
    case 15: return new cGlassGableRoof(id, *a, *b, 1);
    case 16: return new cPagodaHippedRoof(id, *a, *b, 1);
    case 17: return new cPagodaGableRoof(id, *a, *b, 1);
    case 18: return new cPagodaHalfGableRoof(id, *a, *b, 1);
    case 19: return new cDiagonalPagodaHippedRoof(id, *a, *b, 1);
    case 20: return new cDiagonalPagodaGableRoof(id, *a, *b, 1);
    case 21: return new cDiagonalPagodaHalfGableRoof(id, *a, *b, 1);
    case 22: return new cOctogonalRoof(id, *a, *b, 1, 22);
    default: return nullptr;
    }
}

cISGRoof *MakeSnowRoof(uint32_t id, const tRoofCorner *a, const tRoofCorner *b, int32_t type)
{
    switch (type) {
    case 1: return new cHalfGableRoofSnow(id, *a, *b, 1, 1);
    case 2: return new cHalfHippedRoofSnow(id, *a, *b, 1);
    case 3: return new cTallGableRoofSnow(id, *a, *b, 1);
    case 4: return new cGableRoofSnow(id, *a, *b, 1, 4);
    case 5: return new cHippedRoofSnow(id, *a, *b, 1, 5);
    case 6: return new cMansardRoofSnow(id, *a, *b, 1);
    case 7: return new cConicalRoofSnow(id, *a, *b, 1);
    case 8: return new cDomeRoofSnow(id, *a, *b, 1);
    case 9: return new cOctogonalRoofSnow(id, *a, *b, 1, 9);
    case 10: return new cDiagonalGableRoofSnow(id, *a, *b, 1, 10);
    case 11: return new cDiagonalTallGableRoofSnow(id, *a, *b, 1);
    case 12: return new cDiagonalHippedRoofSnow(id, *a, *b, 1, 12);
    case 13: return new cDiagonalHalfGableRoofSnow(id, *a, *b, 1, 13);
    case 14: return new cDiagonalHalfHippedRoofSnow(id, *a, *b, 1);
    // Type 15 has no snow roof.
    case 16: return new cPagodaHippedRoofSnow(id, *a, *b, 1);
    case 17: return new cPagodaGableRoofSnow(id, *a, *b, 1);
    case 18: return new cPagodaHalfGableRoofSnow(id, *a, *b, 1);
    case 19: return new cDiagonalPagodaHippedRoofSnow(id, *a, *b, 1);
    // There are no diagonal pagoda gable or half gable snow classes; 20 and 21 get the plain ones.
    case 20: return new cPagodaGableRoofSnow(id, *a, *b, 1);
    case 21: return new cPagodaHalfGableRoofSnow(id, *a, *b, 1);
    case 22: return new cOctogonalRoofSnow(id, *a, *b, 1, 9);
    default: return nullptr;
    }
}

// A new roof built, then kept under `key` in place of any roof already there.
void KeepRoof(cRoofManager::Roofs &roofs, int32_t key, cISGRoof *made)
{
    if (!made) return;
    const cRZAutoRefCount<cISGRoof> roof(made);
    roof->Rebuild();
    roofs[key] = roof;
}

// 0x313500 (ret 4).
void DetachRoof(cISGRoof *roof)
{
    if (roof) roof->DetachShape();
}

// 0x313de0 (ret 4).
void RebuildRoofObject(cISGRoof *roof)
{
    if (!roof) return;
    DetachRoof(roof);
    roof->Rebuild();
}

// 0x313a80 (ret 0x10): a copy of the named material with its textures replaced, given back to the material manager.
void SetRoofMaterial(const char *name, const char *baseTexture, const char *normalTexture, bool normalEnabled)
{
    nGZSceneGraph::cIMaterialManager *const materials = GetCachedQueriedObject();
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(materials->FindOrLoad(name));
    nGZSceneGraph::cIMaterialDefinition *const material =
        static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->Clone();
    material->SetProperty("stdMatBaseTextureName", baseTexture);
    if (normalTexture) {
        material->SetProperty("stdMatNormalMapTextureName", normalTexture);
        material->SetProperty("stdMatNormalMapTextureEnabled", normalEnabled ? "true" : "false");
    }
    materials->AddMaterial(material, 0);
}
} // namespace

void __cdecl SetTreeFlag10(cIGZUnknown *node, bool value)
{
    if (!node) return;
    nGZSceneGraph::SetFlagInTree(static_cast<nGZSceneGraph::cICompositionTreeNode *>(node), kTreeFlag10,
                                 value);
    cRZAutoRefCount<nGZSceneGraph::cIBoundedNode> bounded;
    if (node->QueryInterface(nGZSceneGraph::cIBoundedNode::kIid, bounded.AsPPVoid())) bounded->SetBoundFlag(value);
}

cRoofManager::cRoofManager()
{
    for (const uint32_t id : {nTSWorld::cWorldRoof::kAddedMessage, nTSWorld::cWorldRoof::kRemovedMessage,
                              nTSWorld::cWorldRoof::kChangedMessage, nTSWorld::cWorldRoof::kVisibilityMessage,
                              nTSWorld::cWorldRoof::kRefreshMessage, kWeatherMessageA, kWeatherMessageB,
                              kWeatherMessageC, kWeatherMessageD}) {
        mMessageIds.insert(id);
    }
}

cRoofManager::~cRoofManager() noexcept = default;

cRoofManager *__cdecl cRoofManager::Create()
{
    return new cRoofManager;
}

uint32_t __cdecl cRoofManager::ClassId()
{
    return kClassId;
}

cRoofManager *__fastcall cRoofManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cRoofManager;
}

bool cRoofManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out || (iid != kUnknownIid && iid != cIRoofManager::kIid)) return false;
    *out = static_cast<cIRoofManager *>(this);
    AddRef();
    return true;
}

uint32_t cRoofManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cRoofManager::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    GZCOM()->GetClassObject(kPerlinNoiseClass, nGZNumerics::cIPerlinNoise::kIid, mNoise.AsPPVoid());
    mNoise->Init(3, 0);
    return true;
}

bool cRoofManager::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    // ORIGINAL-BUG: 0x313c10 drops the frame nodes without taking them out of their scene frames.
    mFrameNodes.clear();
    return true;
}

void cRoofManager::Clear()
{
    ClearRoofs();
    mShapeRefs.clear();
    cISceneManager *const scene = SceneManager();
    const int32_t first = scene->FirstFrame();
    for (size_t i = 0; i < mFrameNodes.size(); ++i) {
        scene->RemoveNodeFromFrame(mFrameNodes[i].Get(), first + static_cast<int32_t>(i));
    }
    mFrameNodes.clear();
}

void cRoofManager::Load()
{
    const WorldRef world;
    for (int32_t level = world->GetMinLevel(); level <= world->GetMaxLevel(); ++level) AddLevelShape(level);
    mWorldRoof = static_cast<nTSWorld::cIWorldRoof *>(world->GetRoofs());
    ApplyRoofPattern(mWorldRoof->GetRoofPattern());
    nTSWorld::RoofIds ids;
    mWorldRoof->GetAllRoofIds(&ids);
    for (const int32_t id : ids) AddWorldRoof(id);
    mRoofsChanged = true;
    for (const auto &node : mFrameNodes) nGZSceneGraph::ResetShapesInTree(node.Get());
}

void cRoofManager::SetLevels(int32_t minLevel, int32_t maxLevel)
{
    const int32_t oldMin = mMinLevel;
    const int32_t oldEnd = oldMin + static_cast<int32_t>(mFrameNodes.size());
    if (oldEnd - 1 == maxLevel && oldMin == minLevel) return;
    mMinLevel = minLevel;
    if (oldMin < oldEnd && oldMin <= maxLevel && minLevel <= oldEnd - 1) {
        const int32_t below = minLevel - oldMin;
        const int32_t above = maxLevel - (oldEnd - 1);
        if (below < 0) {
            for (int32_t i = 0; i < -below; ++i) mShapeRefs.emplace_front();
            for (int32_t i = 1; i <= -below; ++i) CreateLevel(false, oldMin - i);
        } else {
            for (int32_t i = 0; i < below; ++i) PopLevel(false);
        }
        if (above > 0) {
            for (int32_t i = 0; i < above; ++i) mShapeRefs.emplace_back();
            for (int32_t i = 0; i < above; ++i) CreateLevel(true, oldEnd + i);
        } else {
            for (int32_t i = 0; i < -above; ++i) PopLevel(true);
        }
        return;
    }
    mShapeRefs.clear();
    // ORIGINAL-BUG: 0x313720 drops the old frame nodes here without taking them out of their scene frames.
    mFrameNodes.clear();
    const int32_t count = maxLevel - minLevel + 1;
    mShapeRefs.resize(count);
    for (int32_t i = 0; i < count; ++i) CreateLevel(true, minLevel + i);
}

void cRoofManager::ResetLevels(int32_t, int32_t)
{
    const WorldRef world;
    const int32_t count = world->GetLevelCount();
    mMinLevel = world->GetMinLevel();
    mShapeRefs.clear();
    mShapeRefs.resize(count);
    EmptyLevelNodes();
    RemakeFrameNodes();
}

nGZSceneGraph::cIShapeRefNode *cRoofManager::GetLevelNode(int32_t level)
{
    return mShapeRefs[level - mMinLevel].Get();
}

int32_t cRoofManager::FindRoofId(nGZSceneGraph::cIGeometryNode *node)
{
    for (const auto &[key, roof] : mRoofs) {
        if (roof->GetGeometryNode() == node) return key >= kSnowRoofIdBase ? key - kSnowRoofIdBase : key;
    }
    return -1;
}

void cRoofManager::AddRoof(uint32_t id, const tRoofCorner *corner0, const tRoofCorner *corner1, int32_t type)
{
    KeepRoof(mRoofs, static_cast<int32_t>(id), MakeRoof(id, corner0, corner1, type));
}

void cRoofManager::AddSnowRoof(uint32_t id, const tRoofCorner *corner0, const tRoofCorner *corner1, int32_t type)
{
    KeepRoof(mRoofs, static_cast<int32_t>(id) + kSnowRoofIdBase, MakeSnowRoof(id, corner0, corner1, type));
}

void cRoofManager::AddWorldRoof(int32_t id)
{
    const nTSWorld::tRoofObject *const roof = mWorldRoof->GetRoof(id);
    const tRoofCorner corner0 = roof->Corner0();
    const tRoofCorner corner1 = roof->Corner1();
    AddRoof(roof->mRoofId, &corner0, &corner1, roof->mType);
}

void cRoofManager::AddWorldSnowRoof(int32_t id)
{
    const nTSWorld::tRoofObject *const roof = mWorldRoof->GetRoof(id);
    const tRoofCorner corner0 = roof->Corner0();
    const tRoofCorner corner1 = roof->Corner1();
    AddSnowRoof(roof->mRoofId, &corner0, &corner1, roof->mType);
}

void cRoofManager::BuildSnowRoofs()
{
    nTSWorld::RoofIds ids;
    mWorldRoof->GetAllRoofIds(&ids);
    for (const int32_t id : ids) AddWorldSnowRoof(id);
}

void cRoofManager::EmptyLevelNodes()
{
    for (const auto &node : mFrameNodes) {
        if (!node) continue;
        while (node->HasChildren()) node->RemoveChild(node->GetChildren().mCurrent);
    }
}

void cRoofManager::RemakeFrameNodes()
{
    cISceneManager *const scene = SceneManager();
    const int32_t last = scene->LastFrame();
    const int32_t first = scene->FirstFrame();
    for (size_t i = 0; i < mFrameNodes.size(); ++i) {
        const int32_t frame = first + static_cast<int32_t>(i);
        if (frame <= last) scene->RemoveNodeFromFrame(mFrameNodes[i].Get(), frame);
    }
    mFrameNodes.clear();
    for (int32_t frame = first; frame <= last; ++frame) {
        cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> node;
        GZCOM()->GetClassObject(kFrameNodeClass, nGZSceneGraph::cICompositionTreeNode::kIid, node.AsPPVoid());
        scene->AddNodeToFrame(node.Get(), frame);
        mFrameNodes.push_back(node);
    }
}

void cRoofManager::CreateLevel(bool back, int32_t level)
{
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> node;
    GZCOM()->GetClassObject(kFrameNodeClass, nGZSceneGraph::cICompositionTreeNode::kIid, node.AsPPVoid());
    SceneManager()->AddNodeToFrame(node.Get(), level);
    if (back) {
        mFrameNodes.push_back(node);
    } else {
        mFrameNodes.push_front(node);
    }
    AddLevelShape(level);
    if (mWorldRoof) SetTreeFlag10(static_cast<cIGZUnknown *>(node.Get()), mWorldRoof->IsVisible());
}

void cRoofManager::AddLevelShape(int32_t level)
{
    const WorldRef world;
    const int32_t index = level - world->GetMinLevel();
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> shapeRef;
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, shapeRef.AsPPVoid());
    if (cISceneManager *const scene = SceneManager()) {
        scene->AddChildNode(mFrameNodes[index].Get(), shapeRef.Get());
    } else {
        mFrameNodes[index]->AddChild(shapeRef.Get());
    }
    shapeRef->AddLayer("Roof");
    shapeRef->AddLayer("NoHMShadow");
    nGZSceneGraph::SetFlagInTree(mFrameNodes[index].Get(), kRoofNodeFlag, 1);
    mShapeRefs[index] = shapeRef;
}

bool cRoofManager::HasSnowRoofs() const
{
    for (const auto &entry : mRoofs) {
        if (entry.first >= kSnowRoofIdBase) return true;
    }
    return false;
}

void cRoofManager::RemoveSnowRoofs()
{
    for (auto it = mRoofs.begin(); it != mRoofs.end();) {
        if (it->first >= kSnowRoofIdBase) {
            DetachRoof(it->second.Get());
            it = mRoofs.erase(it);
        } else {
            ++it;
        }
    }
}

void cRoofManager::ClearRoofs()
{
    for (const auto &entry : mRoofs) DetachRoof(entry.second.Get());
    mRoofs.clear();
}

void cRoofManager::PopLevel(bool back)
{
    // ORIGINAL-BUG: 0x313350 drops the level's frame node without taking it out of its scene frame.
    if (back) {
        mShapeRefs.pop_back();
        mFrameNodes.pop_back();
    } else {
        mShapeRefs.pop_front();
        mFrameNodes.pop_front();
    }
}

bool cRoofManager::RemoveRoof(int32_t id)
{
    const auto it = mRoofs.find(id);
    if (it == mRoofs.end()) return false;
    DetachRoof(it->second.Get());
    mRoofs.erase(it);
    return true;
}

bool cRoofManager::RebuildRoof(int32_t id)
{
    const auto snow = mRoofs.find(id + kSnowRoofIdBase);
    if (snow != mRoofs.end()) RebuildRoofObject(snow->second.Get());
    const auto roof = mRoofs.find(id);
    if (roof == mRoofs.end()) return false;
    RebuildRoofObject(roof->second.Get());
    return true;
}

bool cRoofManager::ApplyRoofPattern(uint32_t key)
{
    auto *const pattern =
        static_cast<cIRoofPatternProduct *>(TSGlobals()->GetCatalog()->FindRoofPattern(key, true));
    if (!pattern) return false;
    const bool normalEnabled = pattern->IsTopNormalMapEnabled();
    const char *const normal = pattern->TopNormalMapTexture();
    const char *const top = pattern->TopTexture();
    SetRoofMaterial("RoofTop", top, normal, normalEnabled);
    SetRoofMaterial("RoofUnder", pattern->UnderTexture(), nullptr, false);
    SetRoofMaterial("RoofTrim", pattern->TrimTexture(), nullptr, false);
    SetRoofMaterial("RoofEdges", pattern->EdgesTexture(), nullptr, false);
    SetRoofMaterial("RoofMaterialStrips", pattern->TopTexture(), nullptr, false);
    return true;
}

void cRoofManager::UpdateSnow()
{
    const cRZAutoRefCount<cIGZUnknown> weather(static_cast<cIGZUnknown *>(TSGlobals()->GetWeatherInfo()));
    uint32_t snow = 0;
    if (weather) {
        auto *const info = As<ifaces::cITSWeatherInfo>(weather.Get());
        if (info->GetPrecipitationKind() == 1) snow = info->GetPrecipitationIntensity();
    }
    if (HasSnowRoofs()) RemoveSnowRoofs();
    if (snow == 2 && static_cast<cITSMainToolbar *>(GetCachedSingletonB())->PanelMode() == 2) BuildSnowRoofs();
}

bool cRoofManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) {
        return false;
    }
    switch (standard->GetType()) {
    case kWeatherMessageA:
    case kWeatherMessageB:
    case kWeatherMessageC:
    case kWeatherMessageD:
        UpdateSnow();
        break;
    case nTSWorld::cWorldRoof::kAddedMessage: {
        cRZAutoRefCount<nTSWorld::cRoofAddSpec> spec;
        standard->GetIGZUnknown()->QueryInterface(nTSWorld::cRoofAddSpec::kIid, spec.AsPPVoid());
        const tRoofCorner corner0{spec->mAX, spec->mAY, static_cast<uint32_t>(spec->mALevel)};
        const tRoofCorner corner1{spec->mBX, spec->mBY, static_cast<uint32_t>(spec->mBLevel)};
        AddRoof(spec->mId, &corner0, &corner1, spec->mType);
        mRoofsChanged = true;
        break;
    }
    case nTSWorld::cWorldRoof::kRemovedMessage: {
        cRZAutoRefCount<nTSWorld::cRoofAddSpec> spec;
        standard->GetIGZUnknown()->QueryInterface(nTSWorld::cRoofAddSpec::kIid, spec.AsPPVoid());
        RemoveRoof(spec->mId + kSnowRoofIdBase);
        RemoveRoof(spec->mId);
        mRoofsChanged = true;
        break;
    }
    case nTSWorld::cWorldRoof::kChangedMessage: {
        cRZAutoRefCount<nTSWorld::cRoofRemoveSpec> spec;
        standard->GetIGZUnknown()->QueryInterface(nTSWorld::cRoofRemoveSpec::kIid, spec.AsPPVoid());
        RebuildRoof(spec->mId);
        break;
    }
    case nTSWorld::cWorldRoof::kVisibilityMessage: {
        cRZAutoRefCount<nTSWorld::cRoofVisibilityChange> change;
        standard->GetIGZUnknown()->QueryInterface(nTSWorld::cRoofVisibilityChange::kIid, change.AsPPVoid());
        const bool visible = change->mVisible;
        for (const auto &node : mFrameNodes) SetTreeFlag10(static_cast<cIGZUnknown *>(node.Get()), visible);
        break;
    }
    case nTSWorld::cWorldRoof::kRefreshMessage: {
        ClearRoofs();
        nTSWorld::RoofIds ids;
        mWorldRoof->GetAllRoofIds(&ids);
        for (const int32_t id : ids) AddWorldRoof(id);
        mRoofsChanged = true;
        break;
    }
    }
    return true;
}

// 0x311420 (__cdecl): MSVC x86 hidden-sret struct return passes `out` as the first stack argument and returns it in
// eax; keeping `BoundRoofMemberFunc *` matches the binary's exact calling convention and return register.
BoundRoofMemberFunc *__cdecl BindRoofMemberFunc(BoundRoofMemberFunc *out, void *object, void *code, int32_t thisDelta)
{
    out->mObject = object;
    out->mCode = code;
    out->mThisDelta = thisDelta;
    return out;
}

} // namespace nTSSG
