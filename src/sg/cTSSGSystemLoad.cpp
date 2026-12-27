// nTSSG::cTSSGSystem: after a lot or a neighbourhood has loaded (lane JD; slots 20 and 91). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/CommandParser.h" // cIGZExceptionBase
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZCOM.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "ifaces/cILotImposterDisplay.h"
#include "ifaces/cILotSkirt.h"
#include "ifaces/cINHoodAutomata.h"
#include "ifaces/cINHoodOccupantManager.h"
#include "ifaces/cITSCheatSystem.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSWeatherInfo.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h" // GetCachedEffectsManager (0xb39000)
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cAwningManager.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cFenceManager.h"
#include "sg/cFloorManager.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightMapManager.h"
#include "sg/cLightSettings.h"
#include "sg/cLightingManager.h"
#include "sg/cNHoodTerrain.h"
#include "sg/cObjectModule.h"
#include "sg/cPoolManager.h"
#include "sg/cRoofManager.h"
#include "sg/cRugManager.h"
#include "sg/cSceneManager.h"
#include "sg/cTerrain.h"
#include "sg/cTerrainCutoutObjectManager.h"
#include "sg/cWallManager.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSEffectsMaps.h"
#include "ts/cTSOverlayManager.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"

#include <bit>
#include <cstdarg>
#include <cstdio>
#include <string>

namespace {

using nTSSG::SGRef;

// The objects the two slots make on first use (class, interface).
constexpr uint32_t kRoadsClass = 0x8c360cf7, kRoadsIid = 0x6c360cec;         // mLotImposterDisplay
constexpr uint32_t kOccupantClass = 0x6bd49281, kOccupantIid = 0xebd4927b;   // mNHoodOccupants
constexpr uint32_t kRef84Class = 0x0bcc8149, kRef84Iid = 0x8bcc813e;         // mNHoodTerrain
constexpr uint32_t kRef94Class = 0x6c9d07cd, kRef94Iid = 0x4c9d07be;         // mNHoodAutomata
// The interface the car manager's slot 24 object takes from the terrain (lot) or mNHoodTerrain (neighbourhood).
constexpr uint32_t kCarTerrainIid = 0x2c2a7106;

// The settings service's property set (RZFramework slot 5 with these ids).
constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;

// Game text (byte-verified against unpacked image).
constexpr char kEnableLotImpostersName[] = "enableLotImpostersInLot";              // 0xdae4f4
constexpr char kEnableOccupantsName[] = "enableNeighborhoodOccupantsInLot";        // 0xdae4d0
constexpr char kLightingCasName[] = "CAS";                                         // 0xda88f4
constexpr char kLightingLotName[] = "auto";                                        // 0xdaefa0
constexpr char kLightingNhoodDay[] = "neighbourhood";                              // 0xdae884
constexpr char kLightingNhoodNight[] = "neighborhoodnight";                        // 0xdae894
constexpr char kCasEffects[] = "CASfx";                                            // 0xdaefa8
constexpr char kLotEffects[] = "lotfx";                                            // 0xdaefb0
constexpr char kNhoodEffects[] = "neighborhoodfxdaynight";                         // 0xdaeecc
constexpr char kNhoodEffectsSuffix[] = "_nhoodfx";                                 // 0xdaeee4
constexpr size_t kNhoodEffectsSuffixLength = 8;
constexpr char kOnLotLoaded[] = "onLotLoaded";                                     // 0xdaefb8
constexpr char kOnLotLoadedCommand[] = "create onLotLoaded(%d)";                   // 0xdaefc4
constexpr char kOnNhoodLoaded[] = "onNeighborhoodLoaded";                          // 0xdaef68
constexpr char kOnNhoodLoadedCommand[] = "create onNeighborhoodLoaded()";          // 0xdaef80
constexpr char kNeighborhoodName[] = "Neighborhood";                               // 0xdaef58
// The road paths of the neighbourhood kinds (the neighbourhood's slot 18): 3, 7, 6, 5.
struct RoadPath {
    uint32_t kind;
    const char *name;
};
constexpr RoadPath kRoadPaths[] = {
    {3, "EP2_nhoodRoadPath"},          // 0xdaeef0
    {7, "EP6Tropical_nhoodRoadPath"},  // 0xdaef04
    {6, "EP6Mountain_nhoodRoadPath"},  // 0xdaef20
    {5, "EP6FarEast_nhoodRoadPath"},   // 0xdaef3c
};

// The car manager's speed (slot 17), inline immediate 0x40a00000 (mov [esp], 5.0f at 0x24c08f / 0x251f33).
constexpr float kCarSpeed = 5.0f;

// Callees nobody has replaced yet.
nTSWorld::cIWorldDB *PlacementService() { return static_cast<nTSWorld::cIWorldDB *>(GetWorldDB()); }
cITSEffectsManager *CarManager() { return static_cast<cITSEffectsManager *>(GetCachedEffectsManager()); }
ifaces::cITSCheatSystem *CheatHolder() { return static_cast<ifaces::cITSCheatSystem *>(GetCachedCheatSystem()); }

// Clears `ref` and releases what it held.
void Drop(SGRef &ref)
{
    if (void *old = ref.mObject) {
        ref.mObject = nullptr;
        As<cIGZUnknown>(old)->Release();
    }
}

// `ref` made from the framework when it is empty (the framework fetched first, then the old reference dropped), then
// initialised.
template <class Manager, bool (Manager::*InitFn)()> void Ensure(SGRef &ref, uint32_t clsid, uint32_t iid)
{
    if (!ref.mObject) {
        cIGZCOM *framework = GZCOM();
        Drop(ref);
        framework->GetClassObject(clsid, iid, &ref.mObject);
    }
    (As<Manager>(ref.mObject)->*InitFn)();
}

// The car manager's named effect `name`: when it has one (slot 12), `ref` is dropped, given it (slot 14) and started
// (its slot 3 with 0).
void LoadEffect(cITSEffectsManager *cars, const char *name, SGRef &ref)
{
    if (!cars->HasEffect(name)) return;
    Drop(ref);
    if (cars->CreateVisualEffect(name, &ref.mObject)) As<cITSVisualEffect>(ref.mObject)->StartEffect(0u);
}

// The car manager's speed, scene (slot 17 of the scene manager) and level object (slot 18).
void SetUpCars(cITSEffectsManager *cars, nTSSG::cISceneManager *scene)
{
    cars->SetDetail(kCarSpeed);
    cars->SetScene(scene->GetScene());
    cars->SetCamera(scene->GetViewer());
}

// A local reference released (slot 2, not cleared) when it goes.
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

// A reference AddRef'd when taken and released when it goes (null allowed).
template <class T> struct ScopedAddRef {
    T *p;
    explicit ScopedAddRef(T *object) : p(object)
    {
        if (p) As<cIGZUnknown>(p)->AddRef();
    }
    ScopedAddRef(const ScopedAddRef &) = delete;
    ScopedAddRef &operator=(const ScopedAddRef &) = delete;
    ~ScopedAddRef()
    {
        if (p) As<cIGZUnknown>(p)->Release();
    }
};

// A boolean setting (default true) read through `set` (the property set's slot 9 with the name as a service string).
bool ReadSetting(void *set, const char *name)
{
    gz::AnyBoolean value(1);
    {
        GZServiceString key(name);
        As<cIGZPropertySetString>(set)->GetPropertyValue(&key, &value);
    }
    return value.mValue != 0;
}

// The world DB (cached at 0x10cc45c; RZFramework slot 5 with service 0x4a037ee3, iid 0x49ff7d6f, the local reference
// released): worldsvc::CachedWorldDB, inlined here as everywhere.
nTSWorld::cIWorldDB *CameraService() { return static_cast<nTSWorld::cIWorldDB *>(worldsvc::CachedWorldDB()); }

// The partition (cLooseOctreePartitionNode, made from the framework).
constexpr uint32_t kPartitionClass = 0xebfda967, kPartitionIid = 0xebfda963;
constexpr float kHalf = 0.5f;
constexpr float kRoundBias = 12582912.0f;  // 0xd9ff00: 1.5 * 2^23, the integer then in the float's low bits
constexpr uint32_t kRoundBiasBits = 0x4b400000u;
constexpr float kLevelHeight = 3.0f;       // 0xd9ff30: a level's height

// x rounded by the bias trick (x + 0.5 + 1.5 * 2^23, the integer read from the low bits), then one less where that
// equals x exactly.
int32_t RoundBiased(float x)
{
    const float biased = (x + kHalf) + kRoundBias;
    const int32_t whole = static_cast<int32_t>(std::bit_cast<uint32_t>(biased) - kRoundBiasBits);
    return static_cast<float>(whole - 1) == x ? whole - 1 : whole;
}
// An unsigned count as a float, through double as the original converts it.
float CountAsFloat(uint32_t count) { return static_cast<float>(static_cast<double>(count)); }
// The middle of [lo, hi] as the original computes it.
float Middle(float lo, float hi) { return (hi - lo) * kHalf + lo; }

// The cheat command's buffer.
constexpr uint32_t kCommandBufferSize = 0x800;

} // namespace

namespace nTSSG {

bool __cdecl ExecuteCheatCommand(void *parser, const char *format, ...)
{
    char command[kCommandBufferSize];
    va_list args;
    va_start(args, format);
    // ORIGINAL-BUG: _vsnprintf leaves a command of 0x800 characters or more unterminated; the parser reads past it.
    _vsnprintf(command, kCommandBufferSize, format, args);
    va_end(args);
    // Only the game's exceptions are caught (cIGZExceptionBase); anything else goes on up.
    bool ran = true;
    try {
        As<nGZCommandParser::cIBaseParser>(parser)->RunLine(static_cast<const char *>(command));
    } catch (const cIGZExceptionBase &) {
        ran = false;
    }
    return ran;
}

void __cdecl SendStandardMessage(uint32_t type, uint32_t data)
{
    // A standard message from RZMemory, counted while it is sent and released at the end (also when a call unwinds).
    struct Held {
        cRZMessage2Standard *p = nullptr;
        ~Held()
        {
            if (p) p->Release();
        }
    } message;
    message.p = new cRZMessage2Standard;
    if (message.p) message.p->AddRef();
    // ORIGINAL-BUG: a failed allocation is used without a test (the first slot call faults), as is the message server.
    message.p->SetType(type);
    message.p->SetData1(data);
    As<cIGZMessageServer2>(GetCachedMessageServer())->MessageSend(message.p);
}

void cTSSGSystem::ResetScenePartition(bool fromApp)
{
    int32_t sizeX, sizeY;
    int32_t lowLevel, highLevel;
    if (fromApp) {
        auto *view = As<ifaces::cITSNeighborhood>(TSGlobals()->GetNeighborhood());
        const float scale = view->GetTerrainCellSize();
        sizeX = RoundBiased(CountAsFloat(view->GetTerrainWidth()) * scale);
        sizeY = RoundBiased(CountAsFloat(view->GetTerrainHeight()) * scale);
        lowLevel = 0;
        highLevel = 0;
    } else {
        auto *world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
        sizeX = world->GetWidth();
        sizeY = world->GetHeight();
        lowLevel = world->GetMinLevel();
        highLevel = world->GetMaxLevel();
    }
    nGZSceneGraph::cISceneNode *scene = As<cISceneManager>(mSceneManager.mObject)->GetScene();
    if (mScenePartition.mObject) {
        auto *partition = As<nGZSceneGraph::cILooseOctreePartitionNode>(mScenePartition.mObject);
        partition->Clear();
        scene->RemoveChild(partition);
        Drop(mScenePartition);
    }
    cIGZCOM *framework = GZCOM();
    Drop(mScenePartition);
    framework->GetClassObject(kPartitionClass, kPartitionIid, &mScenePartition.mObject);
    if (mScenePartition.mObject) {
        GetWorldDB(); // called, its answer unused
        // The extents as int32 arithmetic that wraps, as the original's.
        const auto twice = [](int32_t v) { return static_cast<int32_t>(static_cast<uint32_t>(v) * 2u); };
        const auto minusTwice = [](int32_t v) { return static_cast<int32_t>(0u - static_cast<uint32_t>(v) * 2u); };
        const auto fourTimes = [](int32_t v) { return static_cast<int32_t>(static_cast<uint32_t>(v) * 4u); };
        const float centre[3] = {
            Middle(static_cast<float>(minusTwice(sizeX)), static_cast<float>(twice(sizeX))),
            Middle(static_cast<float>(minusTwice(sizeY)), static_cast<float>(twice(sizeY))),
            Middle(static_cast<float>(lowLevel) * kLevelHeight, static_cast<float>(highLevel) * kLevelHeight),
        };
        auto *partition = As<nGZSceneGraph::cILooseOctreePartitionNode>(mScenePartition.mObject);
        partition->SetTranslation(centre);
        const float x4 = static_cast<float>(fourTimes(sizeX)), y4 = static_cast<float>(fourTimes(sizeY));
        partition->SetSize(y4 > x4 ? y4 : x4);
    }
    scene->AddChild(As<nGZSceneGraph::cILooseOctreePartitionNode>(mScenePartition.mObject));
}

void cTSSGSystem::RefreshWorldSize(uint32_t sizeX, uint32_t sizeY)
{
    auto *world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    const int32_t low = world->GetMinLevel();
    const int32_t high = world->GetMaxLevel();
    As<cISceneManager>(mSceneManager.mObject)->SetFrameRange(low, high);
    ResetScenePartition(false);
    As<cIFloorManager>(mFloorManager.mObject)->Load(static_cast<int32_t>(sizeX), static_cast<int32_t>(sizeY));
    As<cITerrain>(mTerrain.mObject)->Load(static_cast<int32_t>(sizeX), static_cast<int32_t>(sizeY));
    As<cIFenceManager>(mFenceManager.mObject)->Load(static_cast<int32_t>(sizeX), static_cast<int32_t>(sizeY));
    As<cIRoofManager>(mRoofManager.mObject)->ResetLevels(static_cast<int32_t>(sizeX), static_cast<int32_t>(sizeY));
    for (int i = 0; i < 2; ++i) // the first two overlays: the world's height and the size
        if (void *overlay = mOverlays[i].mObject)
            As<cITSOverlayManager>(overlay)->SetGridSize(world->GetTileSize(), static_cast<int32_t>(sizeX),
                                                         static_cast<int32_t>(sizeY));
}

void cTSSGSystem::PostLoadLot(uint32_t lotId)
{
    nTSWorld::cIWorldDB *placement = PlacementService();
    const uint32_t first = static_cast<uint32_t>(placement->GetWidth());
    const uint32_t last = static_cast<uint32_t>(placement->GetHeight());
    RefreshWorldSize(first, last);
    if (mTerrain.mObject) As<cITerrain>(mTerrain.mObject)->RebuildAll();
    As<cILightMapManager>(mLightMapManager.mObject)->Start();
    if (mFloorManager.mObject) As<cIFloorManager>(mFloorManager.mObject)->RebuildAll();
    if (mRugManager.mObject) As<cIRugManager>(mRugManager.mObject)->Load();
    if (mAwningManager.mObject) As<cIAwningManager>(mAwningManager.mObject)->Load();
    if (mCurvedPoolManager.mObject) As<cICurvedPoolManager>(mCurvedPoolManager.mObject)->Load();
    if (mTerrainCutoutManager.mObject) As<cITerrainCutoutObjectManager>(mTerrainCutoutManager.mObject)->Load();
    if (!mLotFirstLoadDone) {
        PreloadConfigAssets();
        mLotFirstLoadDone = 1;
    }
    As<cIWallManager>(mWallManager.mObject)->Load();
    As<cIFenceManager>(mFenceManager.mObject)->RebuildAll();
    As<cIAwningManager>(mAwningManager.mObject)->RebuildAll();

    if (lotId) {
        Ensure<ifaces::cILotImposterDisplay, &ifaces::cILotImposterDisplay::Init>(mLotImposterDisplay, kRoadsClass,
                                                                                  kRoadsIid);
        if (mLotSkirt.mObject) As<ifaces::cILotSkirt>(mLotSkirt.mObject)->Load();
        ScopedRef set{nullptr};
        if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(kSettingsClass, kSettingsIid, &set.mObject);
        if (ReadSetting(set.mObject, kEnableLotImpostersName)) {
            As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->Load2D(static_cast<int32_t>(lotId));
            As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->SetShown(1u);
        } else {
            As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->SetShown(0u);
        }
        As<ifaces::cILotSkirt>(mLotSkirt.mObject)->Build();
        if (ReadSetting(set.mObject, kEnableOccupantsName)) {
            Ensure<ifaces::cINHoodOccupantManager, &ifaces::cINHoodOccupantManager::Initialize>(
                mNHoodOccupants, kOccupantClass, kOccupantIid);
            As<ifaces::cINHoodOccupantManager>(mNHoodOccupants.mObject)->BuildScene(0u);
        }
        set.ReleaseObject();
    }
    As<cIObjectModule>(mObjectModule.mObject)->UpdatePositions();
    As<cIRoofManager>(mRoofManager.mObject)->Load();
    As<cIPoolManager>(mPoolManager.mObject)->MarkDirty();
    mLotRefreshPending = 1;

    auto *world = As<ifaces::cITSGameStateController>(GetGameStateController());
    auto *lighting = mLightingManager.Get();
    auto *sceneManager = As<cISceneManager>(mSceneManager.mObject);
    lighting->SetSkyLightEnabled(1u);
    lighting->SelectLightSet(world->IsBuildModeOnly() ? kLightingCasName : kLightingLotName);
    lighting->SetupLot(sceneManager);
    if (sceneManager) {
        cILightSettings *sets = lighting->LightSettings();
        sets->Apply(sceneManager->GetScene());
    }
    As<cICurvedPoolManager>(mCurvedPoolManager.mObject)->LoadPools();
    cITSEffectsManager *cars = CarManager();
    if (cars) {
        SetUpCars(cars, sceneManager);
        cars->SetTimeMode(1);
        cars->SetSlotObject(0, As<cIGZUnknown>(mOverlays[0].mObject));
        cars->SetSlotObject(1, As<cIGZUnknown>(mOverlays[2].mObject));
    }
    As<cITSCameraControllerManager>(mViewService.mObject)->SetViewer(sceneManager->GetViewer());
    if (sceneManager->GetViewer()) nGZSceneGraph::AttachChoreoQueue(sceneManager->GetViewer(), mAnimManager.mObject);
    if (cars) {
        LocalRef terrain;
        As<cIGZUnknown>(mTerrain.mObject)->QueryInterface(kCarTerrainIid, &terrain.p);
        As<cITSEffectsMaps>(cars->GetBCC())->SetMap(0u, As<cIGZUnknown>(terrain.p));
        LoadEffect(cars, world->IsBuildModeOnly() ? kCasEffects : kLotEffects, mLotEffects);
    }
    auto *cheats = As<nGZCommandParser::cIBaseParser>(CheatHolder()->GetCommandParser());
    if (cheats->HasDefinition(kOnLotLoaded)) nTSSG::ExecuteCheatCommand(cheats, kOnLotLoadedCommand, lotId);
    if (!world->IsBuildModeOnly()) {
        if (nTSWorld::cIWorldOutsideSupport *view = CameraService()->GetOutsideSupport()) view->Rebuild();
        ScopedAddRef<ifaces::cITSWeatherInfo> app(As<ifaces::cITSWeatherInfo>(TSGlobals()->GetWeatherInfo()));
        if (app.p) {
            nTSSG::SendStandardMessage(0x122ced69, app.p->GetWeatherField25());
            nTSSG::SendStandardMessage(0x322ced70, app.p->GetWeatherField27());
        }
    }
}

void cTSSGSystem::NhoodEntered(void *name, uint32_t flag)
{
    ifaces::cITSNeighborhoodInfo *nhood = As<ifaces::cITSGameStateController>(GetGameStateController())->GetNeighborhoodInfo();
    auto *sceneManager = As<cISceneManager>(mSceneManager.mObject);
    sceneManager->SetFrameRange(0, 0);
    ResetScenePartition(true);
    cITSEffectsManager *cars = CarManager();
    if (cars) {
        SetUpCars(cars, sceneManager);
        ScopedAddRef<ifaces::cITSNeighborhood> camera(As<ifaces::cITSNeighborhood>(TSGlobals()->GetNeighborhood()));
        TSGlobals()->GetNeighborhoodTerrain();
        const float height = camera.p->GetTerrainCellSize();
        const int32_t a = static_cast<int32_t>(camera.p->GetTerrainWidth());
        const int32_t b = static_cast<int32_t>(camera.p->GetTerrainHeight());
        cars->SetTimeMode(0);
        cars->SetSlotObject(0, As<cIGZUnknown>(mOverlays[5].mObject));
        cars->SetSlotObject(1, As<cIGZUnknown>(mOverlays[7].mObject));
        if (mOverlays[5].mObject) As<cITSOverlayManager>(mOverlays[5].mObject)->SetGridSize(height, a, b);
        if (mOverlays[7].mObject) As<cITSOverlayManager>(mOverlays[7].mObject)->SetGridSize(height, a, b);
    }
    Ensure<cINHoodTerrain, &cINHoodTerrain::Init>(mNHoodTerrain, kRef84Class, kRef84Iid);
    As<cINHoodTerrain>(mNHoodTerrain.mObject)->Load();
    auto *lighting = mLightingManager.Get();
    lighting->SetSkyLightEnabled(1u);
    lighting->SelectLightSet(nhood->GetFieldAC() ? kLightingNhoodNight : kLightingNhoodDay);
    lighting->SetupNeighborhood(sceneManager);
    LocalRef terrain;
    if (cars) {
        As<cIGZUnknown>(mNHoodTerrain.mObject)->QueryInterface(kCarTerrainIid, &terrain.p);
        As<cITSEffectsMaps>(cars->GetBCC())->SetMap(0u, As<cIGZUnknown>(terrain.p));
        LoadEffect(cars, kNhoodEffects, mNhoodEffects);
        std::string effects(As<cIGZString>(nhood->GetName())->ToChar());
        effects.append(kNhoodEffectsSuffix, kNhoodEffectsSuffixLength);
        LoadEffect(cars, effects.c_str(), mNhoodLocalEffects);
    }
    Ensure<ifaces::cINHoodOccupantManager, &ifaces::cINHoodOccupantManager::Initialize>(mNHoodOccupants, kOccupantClass,
                                                                                        kOccupantIid);
    As<ifaces::cINHoodOccupantManager>(mNHoodOccupants.mObject)->BuildScene(1u);
    Ensure<ifaces::cILotImposterDisplay, &ifaces::cILotImposterDisplay::Init>(mLotImposterDisplay, kRoadsClass,
                                                                              kRoadsIid);
    As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->Start(name, flag);
    Ensure<ifaces::cINHoodAutomata, &ifaces::cINHoodAutomata::Init>(mNHoodAutomata, kRef94Class, kRef94Iid);
    for (const RoadPath &path : kRoadPaths)
        if (nhood->GetKind() == path.kind) As<ifaces::cINHoodAutomata>(mNHoodAutomata.mObject)->SetRoadPath(path.name);
    cILightSettings *sets = lighting->LightSettings();
    sets->Apply(sceneManager->GetScene());
    As<cITSCameraControllerManager>(mViewService.mObject)->SetViewer(sceneManager->GetViewer());
    As<cITSCameraControllerManager>(mViewService.mObject)->ActivateController(kNeighborhoodName);
    if (sceneManager->GetViewer()) nGZSceneGraph::AttachChoreoQueue(sceneManager->GetViewer(), mAnimManager.mObject);
    auto *cheats = As<nGZCommandParser::cIBaseParser>(CheatHolder()->GetCommandParser());
    if (cheats->HasDefinition(kOnNhoodLoaded)) nTSSG::ExecuteCheatCommand(cheats, kOnNhoodLoadedCommand);
    mWorldLoaded = 1;
    mNhoodRefreshPending = 1;
}

} // namespace nTSSG
