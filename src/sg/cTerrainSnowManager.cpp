// nTSSG::cTerrainSnowManager (lane 261212c, world-lot WL-4Sc): see the header.
#include "sg/cTerrainSnowManager.h"

#include "game/vtable.h" // As
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cITSWeatherInfo.h"
#include "ifaces/cIWallManager.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "sg/SGLightingReceivers.h" // cITSSGSystemSceneManager
#include "sg/SGUtilities.h"         // BindNamedBuilderItems
#include "sg/SgSystemService.h"     // GetCachedStateService, GetCachedSceneManager
#include "sg/cBaseGeometryNode.h"   // GeometrySubsetNames
#include "sg/cGeometryNode.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <new>

namespace nTSSG {

static_assert(sizeof(cTerrainSnowManager) == cTerrainSnowManager::kSize, "cTerrainSnowManager size");
static_assert(sizeof(cTerrainSnowManager::LightSnowLevel) == 0x14, "LightSnowLevel size");
static_assert(offsetof(cTerrainSnowManager, mLightSnowLevels) == 0x08, "mLightSnowLevels");
static_assert(offsetof(cTerrainSnowManager, mRefCount) == 0x1c, "mRefCount");
static_assert(offsetof(cTerrainSnowManager, mInitialised) == 0x20, "mInitialised");
static_assert(offsetof(cTerrainSnowManager, mMinLevel) == 0x24, "mMinLevel");
static_assert(offsetof(cTerrainSnowManager, mMessageIds) == 0x28, "mMessageIds");
static_assert(offsetof(cTerrainSnowManager, mTerrainShapeRef) == 0x30, "mTerrainShapeRef");
static_assert(offsetof(cTerrainSnowManager, mTerrainGeometry) == 0x34, "mTerrainGeometry");
static_assert(offsetof(cTerrainSnowManager, mTerrainSnow) == 0x38, "mTerrainSnow");
static_assert(offsetof(cTerrainSnowManager, mTerrainShape) == 0x3c, "mTerrainShape");
static_assert(offsetof(cTerrainSnowManager, mTerrainDirty) == 0x40, "mTerrainDirty");

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kPropertyServiceId = 0x0ac1887e;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
// The display-list flag kCull (cDisplayListSubsets.cpp): subsets outside the frustum are skipped.
constexpr uint16_t kCullSubsetsFlag = 0x80;
constexpr uint32_t kAddMaterialFlags = 2;

constexpr uint32_t kPrecipKindSnow = 1;
constexpr uint32_t kPrecipKindHail = 3;
constexpr uint32_t kHeavySnowIntensity = 2;
constexpr float kHeavySnowWallHeight = 0.45f; // 0x3ee66666
constexpr float kDefaultWallHeight = 0.2f;    // 0x3e4ccccd

constexpr const char *kShowSnowProperty = "showSnowOnGround";
constexpr const char *kUseSnowForShadowsProperty = "useSnowForShadows";
constexpr const char *kTerrainSnowMaterial = "TerrainSnowMaterial";
constexpr const char *kRoadSnowMaterial = "RoadSnowMaterial";
constexpr const char *kLightSnowMaterial = "LightSnowMaterial";
constexpr const char *kLightSnowMaterialFormat = "LightSnowMaterial_%d";
constexpr const char *kPageProperty = "page";

struct FrameworkServiceRef : ScopedRef {
    FrameworkServiceRef(uint32_t serviceId, uint32_t iid)
    {
        if (cIGZFrameWork *const fw = RZFramework()) fw->GetSystemService(serviceId, iid, &mObject);
    }
    ~FrameworkServiceRef() { ReleaseObject(); }
    FrameworkServiceRef(const FrameworkServiceRef &) = delete;
    FrameworkServiceRef &operator=(const FrameworkServiceRef &) = delete;
};

} // namespace

uint32_t __cdecl TerrainSnowManagerClassId() { return cTerrainSnowManager::kClassId; }

cTerrainSnowManager *__fastcall cTerrainSnowManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTerrainSnowManager;
}

cTerrainSnowManager::cTerrainSnowManager()
{
    mMessageIds.insert(kWeatherMessageA);
    mMessageIds.insert(kWeatherMessageB);
    mMessageIds.insert(kWeatherMessageC);
    mMessageIds.insert(kWeatherMessageD);
}

cTerrainSnowManager::~cTerrainSnowManager() noexcept = default;

cTerrainSnowManager *__cdecl cTerrainSnowManager::Create() { return new cTerrainSnowManager; }

bool cTerrainSnowManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kUnknownIid || iid == cITerrainSnowManager::kIid) {
        *out = static_cast<cITerrainSnowManager *>(this);
    } else if (iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTerrainSnowManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cTerrainSnowManager::Init()
{
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    mInitialised = true;
    FrameworkServiceRef propMgr(kPropertyServiceId, cIGZPropertyManagerString::kIid);
    const GZServiceString key(kShowSnowProperty);
    gz::AnyBoolean defaultShow(1);
    static_cast<cIGZPropertyManagerString *>(propMgr.mObject)
        ->AddNotification(target, kShowSnowPropertyMessage, &key, &defaultShow);
    return true;
}

bool cTerrainSnowManager::Shutdown()
{
    if (mInitialised) {
        cIGZMessageTarget2 *const target = this;
        mMessageIds.RemoveNotifications(target, nullptr);
        mInitialised = false;
    }
    return true;
}

void cTerrainSnowManager::LoadTerrainSnow()
{
    cIGZCOM *com = GZCOM();
    com->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, mTerrainShapeRef.AsPPVoid());
    com = GZCOM();
    com->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, mTerrainShape.AsPPVoid());
    mTerrainShapeRef->AddShape(mTerrainShape.Get());
    if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
        scene->AddNodeToFrame(mTerrainShapeRef.Get(), 0);
    }
    mTerrainShapeRef->SetShapeFlags(kCullSubsetsFlag);
    com = GZCOM();
    com->GetClassObject(cTerrainSnowGeometryNode::kTypeId, cITerrainSnowGeometryNode::kIid, mTerrainSnow.AsPPVoid());
    cITerrainSnowGeometryNode *const snow = mTerrainSnow.Get();
    snow->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, mTerrainGeometry.AsPPVoid());
    mTerrainShape->AddPart(mTerrainGeometry.Get(), 0);
    mTerrainSnow->Initialize();
    mTerrainSnow->Generate();
    mTerrainDirty = true;
}

void cTerrainSnowManager::LoadLightSnow()
{
    // Narrowed: scene manager is present (original dereferences without null check at 0x31ae23).
    auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager());
    SetLevels(0, scene->LastFrame());
}

void cTerrainSnowManager::Clear()
{
    auto *const system = static_cast<cITSSGSystemSceneManager *>(GetCachedStateService());
    if (cISceneManager *const scene = system->GetSceneManager()) {
        gz::AnyBoolean useSnow(0);
        FrameworkServiceRef propSet(kPropertyServiceId, cGZPropertySetString::kIid);
        {
            const GZServiceString key(kUseSnowForShadowsProperty);
            static_cast<cIGZPropertySetString *>(propSet.mObject)->SetProperty(&key, &useSnow);
        }
        if (mTerrainShapeRef) scene->RemoveNodeFromFrame(mTerrainShapeRef.Get(), 0);
        mTerrainShapeRef = nullptr;
    }
    ClearLightSnowLevels();
    mTerrainShape = nullptr;
    mTerrainSnow = nullptr;
    mTerrainGeometry = nullptr;
    mTerrainShapeRef = nullptr;
    mTerrainDirty = false;
}

void cTerrainSnowManager::Update()
{
    if (mTerrainDirty) {
        mTerrainDirty = false;
        if (mTerrainGeometry) {
            mTerrainGeometry->Rebuild();
            BindTerrainSnowMaterials();
        }
    }
    for (uint32_t i = 0; i < mLightSnowLevels.size(); ++i) {
        if (mLightSnowLevels[i].mDirty) {
            mLightSnowLevels[i].mGeometry->Rebuild();
            BindLightSnowMaterials(static_cast<int32_t>(i));
            mLightSnowLevels[i].mDirty = false;
        }
    }
}

void cTerrainSnowManager::GetGrid(const TerrainSnowVertex **vertices, int32_t *columnStride, int32_t *rowStride)
{
    if (mTerrainSnow) mTerrainSnow->GetVertices(vertices, columnStride, rowStride);
}

void cTerrainSnowManager::SetLevels(int32_t minLevel, int32_t maxLevel)
{
    const int32_t oldMin = mMinLevel;
    const int32_t oldEnd = oldMin + static_cast<int32_t>(mLightSnowLevels.size());
    if (oldEnd - 1 == maxLevel && oldMin == minLevel) return;
    mMinLevel = minLevel;
    const int32_t below = minLevel - oldMin;
    const int32_t above = maxLevel - (oldEnd - 1);
    // Mirrors the original's lazy scene-manager cache fill (0x31b7d1).
    (void)GetCachedSceneManager();
    if (oldEnd > oldMin && maxLevel >= oldMin && minLevel <= oldEnd - 1) {
        // ORIGINAL-BUG: levels popped from the front or back are not removed from their scene manager frames
        // (only ClearLightSnowLevels removes them; 0x31b8f0, 0x31ba75).
        if (below < 0) {
            for (int32_t i = 0; i < -below; ++i) mLightSnowLevels.emplace_front();
            for (int32_t i = 1; i <= -below; ++i) CreateLightSnowLevel(oldMin - i);
        } else {
            for (int32_t i = 0; i < below; ++i) mLightSnowLevels.pop_front();
        }
        if (above > 0) {
            for (int32_t i = 0; i < above; ++i) mLightSnowLevels.emplace_back();
            for (int32_t i = 0; i < above; ++i) CreateLightSnowLevel(oldEnd + i);
        } else {
            for (int32_t i = 0; i < -above; ++i) mLightSnowLevels.pop_back();
        }
    } else {
        ClearLightSnowLevels();
        const int32_t count = maxLevel - minLevel + 1;
        mLightSnowLevels.resize(static_cast<size_t>(count));
        for (int32_t i = 0; i < count; ++i) CreateLightSnowLevel(minLevel + i);
    }
}

bool cTerrainSnowManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid())) {
        return false;
    }
    switch (data->GetType()) {
    case kWeatherMessageA:
    case kWeatherMessageB:
    case kWeatherMessageC:
        UpdateSnow();
        break;
    case kWeatherMessageD:
        Clear();
        break;
    case kShowSnowPropertyMessage:
        if (const auto *const show = static_cast<const gz::AnyBoolean *>(data->GetVoid2())) {
            if (show->mValue) UpdateSnow();
            else Clear();
        }
        break;
    default:
        break;
    }
    return true;
}

cTerrainSnowManager::LightSnowLevel &cTerrainSnowManager::LevelAt(int32_t level)
{
    // ORIGINAL-BUG: indexes mLightSnowLevels directly by `level` rather than `level - mMinLevel` (0x31b660).
    return mLightSnowLevels[static_cast<size_t>(level)];
}

void cTerrainSnowManager::ClearLightSnowLevels()
{
    if (mLightSnowLevels.empty()) return;
    auto *const system = static_cast<cITSSGSystemSceneManager *>(GetCachedStateService());
    // Narrowed: scene manager is present when levels are non-empty (original dereferences without null check at 0x31ad52).
    cISceneManager *const scene = system->GetSceneManager();
    const int32_t lastFrame = scene->LastFrame();
    const int32_t count = static_cast<int32_t>(mLightSnowLevels.size());
    for (int32_t i = 0; i < count; ++i) {
        if (i <= lastFrame && mLightSnowLevels[static_cast<size_t>(i)].mShapeRef) {
            scene->RemoveNodeFromFrame(mLightSnowLevels[static_cast<size_t>(i)].mShapeRef.Get(), i);
        }
    }
    mLightSnowLevels.clear();
}

void cTerrainSnowManager::CreateLightSnowLevel(int32_t level)
{
    LightSnowLevel &entry = LevelAt(level);
    cIGZCOM *com = GZCOM();
    com->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, entry.mShapeRef.AsPPVoid());
    com = GZCOM();
    com->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, entry.mShape.AsPPVoid());
    entry.mShapeRef->AddShape(entry.mShape.Get());
    if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
        scene->AddNodeToFrame(entry.mShapeRef.Get(), level);
    }
    entry.mShapeRef->SetShapeFlags(kCullSubsetsFlag);
    com = GZCOM();
    com->GetClassObject(cLightSnowGeometryNode::kTypeId, cILightSnowGeometryNode::kIid, entry.mLightSnow.AsPPVoid());
    cILightSnowGeometryNode *const lightSnow = entry.mLightSnow.Get();
    lightSnow->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, entry.mGeometry.AsPPVoid());
    entry.mLightSnow->PrepareFormat();
    entry.mLightSnow->SetLevel(level);
    entry.mLightSnow->Generate();
    entry.mShape->AddPart(entry.mGeometry.Get(), 0);
    entry.mDirty = true;
}

void cTerrainSnowManager::BindTerrainSnowMaterials()
{
    nGZSceneGraph::BindNamedBuilderItems(kTerrainSnowMaterial, mTerrainGeometry.Get(), mTerrainShape.Get());
}

void __cdecl cTerrainSnowManager::EnsureLightSnowMaterial(int32_t page, cIGZString *outName)
{
    auto *const materials = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    outName->Sprintf(kLightSnowMaterialFormat, page);
    if (materials->IsLoaded(outName->ToChar())) return;
    const nGZSceneGraph::ShapeMaterialHandle handle(kLightSnowMaterial);
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(handle.mIndex);
    cRZAutoRefCount<nGZSceneGraph::cIMaterialDefinition> clone(
        static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->Clone());
    clone->SetMaterialName(outName->ToChar());
    if (page >= 0) {
        cRZString pageText;
        pageText.Sprintf("%d", page);
        clone->SetProperty(kPageProperty, pageText.ToChar());
    }
    materials->AddMaterial(clone.Get(), kAddMaterialFlags);
}

void cTerrainSnowManager::BindLightSnowMaterials(int32_t level)
{
    LightSnowLevel &entry = LevelAt(level);
    GeometrySubsetNames names;
    if (!entry.mLightSnow->ListSubsetNames(&names)) return;
    for (const GeometrySubsetName &item : names) {
        const char *const subset = item.mName.c_str();
        if (level == 0 && item.mValue != 0) {
            entry.mShape->BindMaterial(kRoadSnowMaterial, subset);
        } else {
            cRZString material;
            EnsureLightSnowMaterial(static_cast<int32_t>(item.mValue), &material);
            entry.mShape->BindMaterial(material.ToChar(), subset);
        }
    }
}

void cTerrainSnowManager::UpdateSnow()
{
    const cRZAutoRefCount<cIGZUnknown> weather(static_cast<cIGZUnknown *>(TSGlobals()->GetWeatherInfo()));
    uint32_t intensity = 0;
    if (weather) {
        auto *const info = As<ifaces::cITSWeatherInfo>(weather.Get());
        const uint32_t kind = info->GetPrecipitationKind();
        if (kind == kPrecipKindSnow || kind == kPrecipKindHail) intensity = info->GetPrecipitationIntensity();
    }
    Clear();
    if (worldsvc::CachedWorldDB()->GetWidthF() > 0.0f) {
        FrameworkServiceRef propSet(kPropertyServiceId, cGZPropertySetString::kIid);
        gz::AnyBoolean showSnow(1);
        {
            const GZServiceString key(kShowSnowProperty);
            static_cast<cIGZPropertySetString *>(propSet.mObject)->GetPropertyValue(&key, &showSnow);
        }
        if (showSnow.mValue) {
            if (intensity >= 1) LoadLightSnow();
            if (intensity == kHeavySnowIntensity) {
                gz::AnyBoolean useSnow(1);
                {
                    const GZServiceString key(kUseSnowForShadowsProperty);
                    static_cast<cIGZPropertySetString *>(propSet.mObject)->SetProperty(&key, &useSnow);
                }
                LoadTerrainSnow();
            }
        }
        if (mInitialised) {
            if (auto *const wallMgr = As<ifaces::cITSSGSystem>(GetCachedStateService())->GetWallManager()) {
                if (showSnow.mValue && intensity == kHeavySnowIntensity) {
                    wallMgr->SetSnowHeight(0, kHeavySnowWallHeight);
                } else {
                    As<ifaces::cITSSGSystem>(GetCachedStateService())
                        ->GetWallManager()
                        ->SetSnowHeight(0, kDefaultWallHeight);
                }
            }
        }
    }
}

} // namespace nTSSG
