// nTSSG::cTSSGSystem: the message handler and the helpers it runs (lane IR). See src/sg/cTSSGSystem.h.
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/AnimationLODOptions.h"
#include "ifaces/NbrOwnerInfo.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cILotImposterDisplay.h"
#include "ifaces/cILotSkirt.h"
#include "ifaces/cINHoodOccupantManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "misc/UtilitiesE.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h" // GetCachedEffectsManager (0xb39000)
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/DetailObject.h"
#include "sg/cAwningManager.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cDisplayListCensorRenderStrategy.h"
#include "sg/cFenceManager.h"
#include "sg/cFloorManager.h"
#include "sg/cIDisplayList.h"
#include "sg/cMaterialManager.h"
#include "sg/cNHoodTerrain.h"
#include "sg/cRoofManager.h"
#include "sg/cRugManager.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cSceneManager.h"
#include "sg/cShadowManager.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTerrain.h"
#include "sg/cTerrainCutoutObjectManager.h"
#include "sg/cWallManager.h"
#include "ts/cTSEffectsManager.h"
#include "world/cWorldDB.h"

#include <cstring>

namespace {

// The message's data interface (QueryInterface 0x65297976): slot 8 whether it has a value, slot 9 the value, slot 13
// whether it has an any, slot 15 the any (its value at +4), slot 29 a query (iid, out), slot 32 an object.
constexpr uint32_t kDataIid = 0x65297976;

// The settings service's property set (0x1cbaf3: RZFramework slot 5 with 0x0ac1887e / 0x4bb0d269) and its slot 9,
// which reads a property into an any.
constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr char kEnableLotImpostersName[] = "enableLotImpostersInLot";
constexpr char kEnableOccupantsName[] = "enableNeighborhoodOccupantsInLot";

// The neighbourhood occupant manager (class 0x6bd49281, interface 0xebd4927b).
constexpr uint32_t kOccupantClass = 0x6bd49281;
constexpr uint32_t kOccupantIid = 0xebd4927b;

// The world the lot options apply to: GetGameStateController's slot 5 says which (0x0bea28c2 a lot), slot 9 the lot, whose
// slot 18 is its id.
constexpr uint32_t kLotWorld = 0x0bea28c2;

// A reference released at the end of its scope (the original's local references: slot 2, not cleared).
struct LocalRef {
    void *p = nullptr;
    LocalRef() = default;
    LocalRef(const LocalRef &) = delete;
    LocalRef &operator=(const LocalRef &) = delete;
    ~LocalRef()
    {
        if (p) As<cIGZUnknown>(p)->Release();
    }
};

// The any the data carries when it has one (its value at +4). Null when the data, or its any, is missing.
const uint8_t *AnyOf(cIGZMessage2Standard *data)
{
    if (!data || !data->HasData2()) return nullptr;
    return static_cast<const uint8_t *>(data->GetVoid2());
}

// A boolean setting (default true) read through the settings service's property set; the set is held until the end of
// the scope (ScopedRef::ReleaseObject, as the original).
struct Setting {
    ScopedRef set{nullptr};
    bool on;
    explicit Setting(const char *name)
    {
        gz::AnyBoolean value(1);
        if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(kSettingsClass, kSettingsIid, &set.mObject);
        {
            GZServiceString key(name);
            As<cIGZPropertySetString>(set.mObject)->GetPropertyValue(&key, &value);
        }
        on = value.mValue != 0;
    }
    Setting(const Setting &) = delete;
    Setting &operator=(const Setting &) = delete;
    ~Setting() { set.ReleaseObject(); }
};

// The current lot's id when the world is a lot that has one (the original asks slot 9 again for every use).
bool CurrentLotId(uint32_t &id, bool wantId)
{
    auto *world = As<ifaces::cITSGameStateController>(GetGameStateController());
    if (world->GetModeId() != kLotWorld) return false;
    if (!world->GetNeighborhoodSubInfo()) return false;
    if (!As<ifaces::cITSLotInfo>(world->GetNeighborhoodSubInfo())->GetLotNumber()) return false;
    if (wantId) id = As<ifaces::cITSLotInfo>(world->GetNeighborhoodSubInfo())->GetLotNumber();
    return true;
}

// Release the old occupant manager, then call Initialize() and BuildScene(0u) on its replacement.
void RecreateOccupants(nTSSG::SGRef &ref)
{
    cIGZCOM *framework = GZCOM();
    if (void *old = ref.mObject) {
        ref.mObject = nullptr;
        As<cIGZUnknown>(old)->Release();
    }
    framework->GetClassObject(kOccupantClass, kOccupantIid, &ref.mObject);
    As<ifaces::cINHoodOccupantManager>(ref.mObject)->Initialize();
    As<ifaces::cINHoodOccupantManager>(ref.mObject)->BuildScene(0u);
}

} // namespace

namespace nTSSG {

bool cTSSGSystem::DoMessage(void *message)
{
    if (!message) return false;
    LocalRef held;
    auto *incoming = As<cIGZMessage2>(message);
    incoming->QueryInterface(kDataIid, &held.p);
    auto *data = As<cIGZMessage2Standard>(held.p);
    const uint32_t type = incoming->GetType();
    switch (type) {
    // ---- start-up steps and commands (ids 0x8d..0xd8) ----
    case 0x8d: mMaterialReloadDelay = 10; return true;
    case 0x9a: mWorldLoaded = 1; return true;
    case 0xb4: mWorldLoaded = 0; return true;
    case 0x9d: TouchEntry(data->GetData1()); return true;
    case 0xb2:
        if (data->HasData1()) SetParserValue(data->GetData1());
        return true;
    case 0xb3:
        if (data->HasData1()) PostLoadLot(data->GetData1());
        return true;
    case 0xb5: ClearLotForLoad(); return true;
    case 0xb9: ClearLot(); return true;
    case 0xd7: SaveNeighborhoodAnimation(); return true;
    case 0xd8: LoadNeighborhoodAnimation(); return true;
    case 0xb8: {
        LocalRef queried;
        if (data->GetString(0x089b7dc8u, &queried.p))
            NhoodEntered(queried.p, data->GetData1() != 0);
        return true;
    }
    case 0xbb:
    case 0xbc: {
        // 0x1d4ab0: the data's object, as interface 0xeb54e473.
        auto *source = data->GetIGZUnknown();
        LocalRef queried;
        source->QueryInterface(0xeb54e473u, &queried.p);
        if (queried.p) {
            if (type == 0xbb) Load(queried.p);
            else Save(queried.p);
        }
        return true;
    }
    case 0xcf: CreateManagers(); return true;
    case 0xd0: ReleaseManagers(); return true;
    case 0xd3: ReadShaderOptions(); return true;
    case 0xd4: SetUpLights(); return true;

    // ---- shadows: the shadow manager's slot 6(kind, on) ----
    case 0x0be33684:
    case 0x8be6f77b:
    case 0x8be6f77c: {
        if (!data) return true;
        if (!data->HasData2() || !mShadowManager.mObject) return true;
        const uint8_t *any = static_cast<const uint8_t *>(data->GetVoid2());
        if (!any) return true;
        const uint32_t kind = type == 0x0be33684 ? 2 : type == 0x8be6f77c ? 1 : 0;
        As<cIShadowManager>(mShadowManager.mObject)->SetOption(kind, any[4]);
        return true;
    }

    // ---- options stored on the object ----
    case 0x0cdc679b: // animationPermanentCache
    case 0xabfc20da: // animationLOD
    case 0x8c1827f2: // displayPaths
    case 0xac1827fc: // displayLookAtBoxes
    case 0x8d9a22c3: // displayMissingAnimations
    case 0x2cea9fb2: // animationTimerIsMaster
    case 0xccdc9639: // animationPrediction
    case 0x4ef8bd75: // animationBackgroundLoad
    case 0x2d8812c4: // debugCinematics
    case 0x8dc9d24a: // renderInsideVisibleObjects (a dword)
    {
        const uint8_t *any = AnyOf(data);
        if (!any) return true;
        switch (type) {
        case 0x0cdc679b: mRenderOptions[0] = any[4]; break;
        case 0xabfc20da:
            mRenderOptions[1] = any[4];
            if (mObjectModule.mObject) As<ifaces::AnimationLODOptions>(mObjectModule.mObject)->SetAnimationLOD(any[4]);
            break;
        case 0x8c1827f2: mRenderOptions[2] = any[4]; break;
        case 0xac1827fc: mRenderOptions[3] = any[4]; break;
        case 0x8d9a22c3: mRenderOptions[4] = any[4]; break;
        case 0x2cea9fb2: mRenderOptions[5] = any[4]; break;
        case 0xccdc9639: mRenderOptions[6] = any[4]; break;
        case 0x4ef8bd75: mRenderOptions[7] = any[4]; break;
        case 0x2d8812c4: mRenderOptions[8] = any[4]; break;
        default: std::memcpy(&mRenderInsideVisibleObjects, any + 4, sizeof(mRenderInsideVisibleObjects)); break;
        }
        return true;
    }

    // ---- the animation system ----
    case 0x0c7bfea6: // animationFrameSampling: slot 12(on)
        if (const uint8_t *any = AnyOf(data)) mAnimSystem->SetChannelStrategyMode(any[4]);
        return true;
    case 0x0cdc6794: // animationCacheSize: slot 20(size in KB << 10)
        if (const uint8_t *any = AnyOf(data)) {
            uint32_t size;
            std::memcpy(&size, any + 4, sizeof(size));
            mAnimSystem->SetCacheLimit(size << 10);
        }
        return true;

    // ---- managers told directly ----
    case 0x2beb0d4c: // renderInsideObjectOnlyOnSelectedSimLevel
        if (const uint8_t *any = AnyOf(data)) SetInsideObjectOnlyOnSelectedSimLevel(any[4]);
        return true;
    case 0x2cae6756: // displayNeighborhoodWater: +0x84 slot 18(on); the any is not tested for null
        if (mNHoodTerrain.mObject && data && data->HasData2())
            As<cINHoodTerrain>(mNHoodTerrain.mObject)->SetWaterVisible(
                static_cast<const uint8_t *>(data->GetVoid2())[4] != 0);
        return true;
    case 0x4c60901a: // displayLotImposters: +0x90 slot 7(on); the any is not tested for null
        if (mLotImposterDisplay.mObject && data && data->HasData2())
            As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->SetShown(
                static_cast<const uint8_t *>(data->GetVoid2())[4]);
        return true;
    case 0x4c7ab209: { // lotTerrainLighting: the data and its any are used untested
        const uint8_t *any = static_cast<const uint8_t *>(data->GetVoid2());
        if (mTerrain.mObject) As<cITerrain>(mTerrain.mObject)->ShowOverlay(any[4] != 0);
        return true;
    }
    case 0xac730900: // lotTerrainCanvas, lotTerrainPaints, lotWater: the terrain's slot 24(index 0..2, on)
    case 0xac730901:
    case 0xac730902: {
        const uint32_t index = incoming->GetType() + 0x538cf700u;
        const uint8_t *any = static_cast<const uint8_t *>(data->GetVoid2());
        if (mTerrain.mObject) As<cITerrain>(mTerrain.mObject)->ShowLayer(index, any[4] != 0);
        return true;
    }
    case 0x6c618b86: // displayNeighborhoodFlora / Roads / RoadsWithModel / Props: the occupants' slot 6(kind, on)
    case 0x4c618b90:
    case 0xac618b98:
    case 0x0c618ba0: {
        const uint32_t again = incoming->GetType();
        uint32_t kind;
        if (again == 0x6c618b86) kind = 0;
        else if (again == 0x4c618b90) kind = 1;
        else if (again == 0xac618b98) kind = 2;
        else if (again == 0x0c618ba0) kind = 3;
        else return false;
        if (mNHoodOccupants.mObject && data && data->HasData2())
            As<ifaces::cINHoodOccupantManager>(mNHoodOccupants.mObject)->SetLayerVisible(
                kind, static_cast<const uint8_t *>(data->GetVoid2())[4]);
        return true;
    }
    case 0xec3f494d: // carsCompact: the +0xb39000 object's slot 31(3, on)
        if (const uint8_t *any = AnyOf(data)) {
            void *cars = GetCachedEffectsManager();
            As<cITSEffectsManager>(cars)->SetDebugBit(3u, any[4] != 0);
        }
        return true;
    case 0x2b4d18fb: data->GetData1(); return true;

    // ---- materials ----
    case 0x925df53f:
        As<nGZSceneGraph::cIMaterialManager>(GetCachedQueriedObject())->ReloadMaterialType("TerrainWater");
        RefreshMaterials();
        return true;
    case 0x522ced95:
    case 0xb23b7d66:
    case 0xb23b7d6f:
    case 0xd23b7d7c: ReloadMaterials(); return true;

    // ---- the lot's level range, then message 0xd5 ----
    case 0x2b4d1900: {
        auto *placement = As<nTSWorld::cIWorldDB>(GetWorldDB());
        const int32_t first = placement->GetMinLevel();
        const int32_t last = placement->GetMaxLevel();
        SetLevelRange(first, last);
        auto *raw = new cRZMessage2Standard; // Class-specific noexcept operator new uses RZMemory::Malloc.
        LocalRef posted;
        posted.p = raw;
        if (raw) raw->AddRef();
        raw->SetType(0xd5u); // used untested, as the original
        void *server = GetCachedMessageServer();
        As<cIGZMessageServer2>(server)->MessageSend(raw);
        return true;
    }

    // ---- the lot options (lotSkirtSizeIncrease, enableLotImpostersInLot, enableNeighborhoodOccupantsInLot) ----
    case 0x2f9dc7f9: {
        uint32_t lot = 0;
        if (!CurrentLotId(lot, true)) return true;
        if (mLotSkirt.mObject) {
            As<ifaces::cILotSkirt>(mLotSkirt.mObject)->Load();
            As<ifaces::cILotSkirt>(mLotSkirt.mObject)->SetShown(0u);
        }
        if (mLotImposterDisplay.mObject) {
            Setting imposters(kEnableLotImpostersName);
            if (imposters.on) As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->Load2D(lot);
        }
        if (mNHoodOccupants.mObject) {
            Setting occupants(kEnableOccupantsName);
            if (occupants.on) {
                As<ifaces::cINHoodOccupantManager>(mNHoodOccupants.mObject)->Shutdown();
                RecreateOccupants(mNHoodOccupants);
            }
        }
        if (mLotSkirt.mObject) As<ifaces::cILotSkirt>(mLotSkirt.mObject)->SetShown(1u);
        return true;
    }
    case 0x4f9dc80b: {
        uint32_t lot = 0;
        if (!CurrentLotId(lot, true)) return true;
        if (!mLotImposterDisplay.mObject) return true;
        Setting imposters(kEnableLotImpostersName);
        if (imposters.on) {
            As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->SetShown(1u);
            As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->Load2D(lot);
        } else {
            As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->SetShown(0u);
        }
        return true;
    }
    case 0x4f9dc81a: {
        uint32_t unused = 0;
        if (!CurrentLotId(unused, false)) return true;
        Setting occupants(kEnableOccupantsName);
        if (occupants.on) {
            if (mNHoodOccupants.mObject) As<ifaces::cINHoodOccupantManager>(mNHoodOccupants.mObject)->Shutdown();
            RecreateOccupants(mNHoodOccupants);
        } else if (void *current = mNHoodOccupants.mObject) {
            As<ifaces::cINHoodOccupantManager>(current)->Shutdown();
            if (void *old = mNHoodOccupants.mObject) {
                mNHoodOccupants.mObject = nullptr;
                As<cIGZUnknown>(old)->Release();
            }
        }
        return true;
    }
    default: return false;
    }
}

void cTSSGSystem::SetLevelRange(int32_t first, int32_t last)
{
    auto *placement = As<nTSWorld::cIWorldDB>(GetWorldDB());
    placement->GetWidth();
    placement->GetHeight();
    if (void *scene = mSceneManager.mObject) {
        As<cISceneManager>(scene)->FirstFrame();
        int32_t had = As<cISceneManager>(mSceneManager.mObject)->LastFrame();
        As<cISceneManager>(mSceneManager.mObject)->SetFrameRange(first, last);
        if (last > had)
            for (int32_t level = had + 1; level <= last; ++level)
                As<cISceneManager>(mSceneManager.mObject)->SetFrameFlag(level, 0u);
    }
    if (mFloorManager.mObject) As<cIFloorManager>(mFloorManager.mObject)->SetLevels(first, last);
    if (mWallManager.mObject) As<nTSSG::cIWallManager>(mWallManager.mObject)->SetLevelRange(first, last);
    if (mFenceManager.mObject) As<cIFenceManager>(mFenceManager.mObject)->SetLevels(first, last);
    if (mRoofManager.mObject) As<cIRoofManager>(mRoofManager.mObject)->SetLevels(first, last);
    if (mRugManager.mObject) As<cIRugManager>(mRugManager.mObject)->SetLevels(first, last);
    if (mAwningManager.mObject) As<cIAwningManager>(mAwningManager.mObject)->SetLevels(first, last);
    if (mCurvedPoolManager.mObject) As<cICurvedPoolManager>(mCurvedPoolManager.mObject)->Load();
    if (mTerrainCutoutManager.mObject) As<cITerrainCutoutObjectManager>(mTerrainCutoutManager.mObject)->Load();
}

void cTSSGSystem::ReloadMaterials()
{
    // 0x2556a0: the ten material names, in the original's order.
    static constexpr const char *kNames[] = {
        "LotSkirtMaterialDefinition", "LotSkirtRoadMaterialDefinition", "ImposterRoofMaterial",
        "ImposterDualPackedSliceMaterial", "RoofTopMaterial", "NeighborhoodTerrainPaint", "LightSnow",
        "PartiallyUnderWaterMaterial", "TerrainSnowShader", "RoofSnowShader"};
    auto *materials = As<nGZSceneGraph::cIMaterialManager>(GetCachedQueriedObject());
    for (const char *name : kNames) materials->ReloadMaterialType(name);
    RefreshMaterials();
}

void cTSSGSystem::RefreshMaterials()
{
    void *detail = nGZSceneGraph::GetDetailObject();
    if (!detail) return;
    auto *source = As<nGZSceneGraph::cIDisplayList>(detail)->GetRenderStrategy();
    LocalRef refresher;
    if (source && source->QueryInterface(cITSDisplayListRenderStrategy::kIid, &refresher.p))
        As<cITSDisplayListRenderStrategy>(refresher.p)->Invalidate();
}

void cTSSGSystem::TouchEntry(uint32_t id)
{
    void *registry = TSGlobals()->GetNeighborManager();
    auto *entry = As<ifaces::cITSNeighborManager>(registry)->GetNeighbor(int16_t(id), 1u);
    if (!entry) return;
    auto *owner = entry->GetPersonData();
    if (!owner) return;
    auto *target = owner->GetOwnerInfo();
    cRZString name;
    target->GetName(&name);
}

} // namespace nTSSG
