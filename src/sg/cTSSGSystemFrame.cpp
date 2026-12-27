// nTSSG::cTSSGSystem: the per-frame update (lane JD; slot 17). See src/sg/cTSSGSystem.h.
#include "sg/DetailObject.h"
#include "sg/cTSSGSystem.h"
#include "world/WorldHeights.h"
#include "sg/cTSSGSystemRefs.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Rigid.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cFileParser.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cILotImposterDisplay.h"
#include "ifaces/cINHoodAutomata.h"
#include "ifaces/cINHoodOccupantManager.h"
#include "ifaces/cITSConfigurationChangeManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectAssetCollector.h"
#include "ifaces/cITSWeatherInfo.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "misc/UtilitiesE.h"
#include "rz/ServiceGetters.h" // GetCachedEffectsManager (0xb39000)
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "sg/SGLightInterfaces.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"
#include "sg/cAwningManager.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cDisplayListCensorRenderStrategy.h"
#include "sg/cFenceManager.h"
#include "sg/cFloorManager.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIDisplayList.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLODLevels.h"
#include "sg/cLightMapManager.h"
#include "sg/cLightRigManager.h"
#include "sg/cLightingManager.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cNHoodTerrain.h"
#include "sg/cObject.h"
#include "sg/cObjectModule.h"
#include "sg/cPoolManager.h"
#include "sg/cRugManager.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cSceneManager.h"
#include "sg/cShadowManager.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTerrain.h"
#include "sg/cTerrainCutoutObjectManager.h"
#include "sg/cTerrainSnowManager.h"
#include "sg/cViewerRefNodeImpl.h"
#include "sg/cWallManager.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSEffectsManager.h"

#include <cmath>
#include <cstring>
#include <limits>

namespace {

using nTSSG::VirtualBase;

// A tick or counter that has not been set.
constexpr int32_t kNoTick = int32_t(0x80000100);
// The statistics buckets (one a second of ticks, ten of them).
constexpr uint32_t kStatBuckets = 10;
constexpr int32_t kStatBucketTicks = 1000;
// Simulation time running backwards by more than this many ticks resets the reference.
constexpr int32_t kSimRewind = 10000;
// GetGameStateController's slot 5 for a lot.
constexpr uint32_t kLotWorld = 0x0bea28c2;

// Game constants (byte-verified against unpacked image).
constexpr float kMilliF = 0.001f;             // 0xda20dc (0x3a83126f)
constexpr double kMilliD = 0.001;             // 0xdaf070 (0x3f50624dd2f1a9fc)
constexpr float kClockWrap = 3600.0f;         // 0xdaf078 (0x45610000)
constexpr float kPi = 3.14159274f;            // 0xda77d8 (0x40490fdb)
constexpr float kOne = 1.0f;                  // 0xd9c698 (0x3f800000)
constexpr float kHalf32 = 0.5f;               // 0xd9c694 (0x3f000000)
constexpr double kHalf = 0.5;                 // 0xda1870 (0x3fe0000000000000)

// Game text (byte-verified against unpacked image): the settings' shader switch, the object fade properties.
constexpr char kReparseShaders[] = "reparseShaders";           // 0xdae768
constexpr char kFadeDistance[] = "objectFadeDistance";         // 0xdae830
constexpr char kFadeFalloff[] = "objectFadeFalloff";           // 0xdae844
constexpr char kFadeAllObjects[] = "objectFadeAllObjects";     // 0xdae858
constexpr char kFadeCineCam[] = "objectFadeCineCam";           // 0xdae870

// The settings service's property set (RZFramework slot 5 with these ids).
constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;

// Callees nobody has replaced yet.
ifaces::cTSSimulator *LiveHousehold() { return As<ifaces::cTSSimulator>(GetCachedSimulator()); }
nGZSceneGraph::cIDisplayList *DetailObject() { return As<nGZSceneGraph::cIDisplayList>(nGZSceneGraph::GetDetailObject()); }
cITSEffectsManager *CarManager() { return static_cast<cITSEffectsManager *>(GetCachedEffectsManager()); }
uint8_t IsNight(void *time) { return worldheights::IsPointOutside(static_cast<const float *>(time)) ? 1 : 0; }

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

// A stopwatch count in milliseconds as seconds, the way the original converts it (unsigned to double, to float, times
// the float 0.001).
float Seconds(uint32_t milliseconds) { return static_cast<float>(static_cast<double>(milliseconds)) * kMilliF; }

// The forward axis the camera's rotation turns (0xff78f4, .data, only read by original at 0x24817d and 0x24662a: {0, 1, 0}).
constexpr float kForwardAxis[3] = {0.0f, 1.0f, 0.0f};
// Game constants (byte-verified against unpacked image): the share of an actor's height cut from its top and from its
// bottom (the head and the feet), the share of the bounds' half-diagonal that counts.
constexpr float kTopCut = 0.05f;       // 0xdaf068 (0x3d4ccccd)
constexpr float kBottomCut = 0.3f;     // 0xdadf5c (0x3e99999a)
constexpr float kRadiusShare = 0.6f;   // 0xdaf06c (0x3f19999a)
// An actor whose trimmed bounds' half-diagonal is under this counts only when its slot 120 object's slot 98 is this kind.
constexpr int32_t kSmallActorKind = 2;
// The bounds query's skip flag (0xae7d00: children with flag 15 are left out).
constexpr int32_t kBoundsFlags = 0xf;

struct Box {
    float min[3];
    float max[3];
};

// An empty box: every minimum the largest float, every maximum its negative.
void Empty(float *box)
{
    for (int i = 0; i < 3; ++i) box[i] = std::numeric_limits<float>::max(), box[i + 3] = -std::numeric_limits<float>::max();
}

void ActorBounds(Box *box, nGZSceneGraph::cICompositionTreeNode *scene, void *actor)
{
    nGZSceneGraph::GrowByShapeBounds(reinterpret_cast<float *>(box), kBoundsFlags, scene,
                                     static_cast<nGZSceneGraph::cICompositionTreeNode *>(actor));
}
void Grow(float *bounds, const Box *box)
{
    reinterpret_cast<nGZCompGeom::BoundBox *>(bounds)->Grow(*reinterpret_cast<const nGZCompGeom::BoundBox *>(box));
}
float Dot(const float *a, const float *b) { return static_cast<float>(nGZCompGeom::Dot87(a, b)); } // 0x18fbf0, ours
const char *ActorName(void *actor) // 0xae7900, ours
{
    return nGZSceneGraph::GetNodeTag(static_cast<nGZSceneGraph::cICompositionTreeNode *>(actor));
}

// The length of (x, y, z), squared in float, the root taken in double.
float Length(float x, float y, float z) { return static_cast<float>(std::sqrt(static_cast<double>(x * x + y * y + z * z))); }

// Game text (byte-verified against unpacked image): the screen-effect skybox material and its texture property, the
// reflection skybox material, the texture kind that is copied, the reflection material's property.
constexpr char kScreenSkybox[] = "ScreenEffectSkyboxMaterial";     // 0xdaee38
constexpr char kScreenTexture[] = "screenEffectTexture";           // 0xdaee54
constexpr char kReflectionSkybox[] = "nhoodreflectionskybox";      // 0xdaee68
constexpr char kEnvCube[] = "envcube";                             // 0xdaee80
constexpr char kSkyboxCubeTexture[] = "skyboxCubeTexture";         // 0xdaee88

} // namespace

namespace nTSSG {

void RefreshNhoodShaders()
{
    auto *manager = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    const nGZSceneGraph::MaterialInfo screen = manager->GetInfoByName(kScreenSkybox);
    if (screen.name == nullptr || screen.material == nullptr) return;
    const char *texture = As<nGZSceneGraph::cIMaterialDefinition>(screen.material)->FindProperty(kScreenTexture);
    nGZSceneGraph::ShapeMaterialHandle copied;
    nGZSceneGraph::ShapeMaterialHandle reflection(kReflectionSkybox);
    if (reflection.mIndex == -1) return;
    const nGZSceneGraph::MaterialInfo info = manager->GetInfo(reflection.mIndex);
    ScopedAddRef<nGZSceneGraph::cIMaterialDefinition> object(
        As<nGZSceneGraph::cIMaterialDefinition>(info.material)->Clone());
    if (std::strstr(texture, kEnvCube) == nullptr) return;
    // The object is used unchecked (the original does too).
    object.p->SetProperty(kSkyboxCubeTexture, texture);
    nGZSceneGraph::ShapeMaterialHandle added(
        static_cast<int32_t>(manager->AddMaterial(static_cast<cIGZUnknown *>(object.p), 0)));
    copied.Assign(added);
}

void cTSSGSystem::Update()
{
    if (!mLightsSetUp || !mWorldLoaded) return;
    uint32_t elapsed = mFrameWatch.Elapsed();
    mFrameWatch.Restart();
    if (mMinFrameTime && elapsed < mMinFrameTime) elapsed = mMinFrameTime;
    uint32_t simElapsed = LiveHousehold()->IsPaused() ? 0 : elapsed;
    ReparseChangedFiles();

    ScopedRef settings{nullptr};
    if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(kSettingsClass, kSettingsIid, &settings.mObject);
    if (settings.mObject) {
        gz::AnyBoolean reparse(0);
        {
            GZServiceString key(kReparseShaders);
            As<cIGZPropertySetString>(settings.mObject)->GetPropertyValue(&key, &reparse);
        }
        if (reparse.mValue) {
            {
                GZServiceString key(kReparseShaders);
                gz::AnyBoolean off(0);
                As<cIGZPropertySetString>(settings.mObject)->SetProperty(&key, &off);
            }
            static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject())->ReloadAll(nullptr, 1u);
        }
    }
    As<nGZSceneGraph::cISceneGraphSystem>(mScene.mObject)->GetLODLevels()->Update();
    DetailLevelCell() = DetailObject()->GetFrame();

    const uint32_t clockSpan =
        As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() == kLotWorld ? simElapsed : elapsed;
    mAnimClock = Seconds(clockSpan) + mAnimClock;
    if (mAnimClock > kClockWrap) mAnimClock = mAnimClock - kClockWrap;

    void *clock = GetAnimTimer();
    auto *timer = As<nGZSceneDBAnim::cIAnimTimer>(VirtualBase(clock, 4, 2));
    const int32_t tick = timer->GetTicks();
    int32_t tickDelta = 0;
    if (tick != mCounter194) {
        As<nGZSceneDBAnim::cIAnimManager>(GetAnimManager())->Update(true, true);
        const int32_t previous = mCounter194;
        mCounter194 = tick;
        EndCinematic(0u);
        tickDelta = previous == kNoTick ? 0 : int32_t(uint32_t(tick) - uint32_t(previous));
    }
    if (mRenderOptions[5]) {
        const int32_t simTick = static_cast<int32_t>(timer->GetTime());
        if (simTick > mCounter198) {
            simElapsed = uint32_t(simTick) - uint32_t(mCounter198);
            mCounter198 = simTick;
        } else {
            simElapsed = 0;
            if (int32_t(uint32_t(mCounter198) - uint32_t(simTick)) > kSimRewind) mCounter198 = simTick;
        }
    }

    // Resource statistics: a new bucket every second of ticks; all of them reset when the next one was never started.
    const uint32_t bucket = mStatBucket;
    const uint32_t next = bucket < kStatBuckets - 1 ? bucket + 1 : 0;
    if (mStatBucketStart[next] == kNoTick) {
        for (uint32_t i = 0; i < kStatBuckets; ++i) {
            mStatBucketStart[i] = tick;
            mPersistHitsFlagged[i] = 0;
            mCacheHits[i] = 0;
            mCacheHitsFlagged[i] = 0;
            mPersistHits[i] = 0;
            mPersistTimeFlagged[i] = 0;
            mPersistTime[i] = 0;
        }
    }
    // The stored bucket is not range-checked here (only 0..9 are ever stored).
    if (int32_t(uint32_t(tick) - uint32_t(mStatBucketStart[bucket])) >= kStatBucketTicks) {
        uint32_t fresh = bucket + 1;
        mStatBucket = fresh;
        if (fresh >= kStatBuckets) mStatBucket = fresh = 0;
        mStatBucketStart[fresh] = tick;
        mPersistHitsFlagged[mStatBucket] = 0;
        mCacheHits[mStatBucket] = 0;
        mCacheHitsFlagged[mStatBucket] = 0;
        mPersistHits[mStatBucket] = 0;
        mPersistTimeFlagged[mStatBucket] = 0;
        mPersistTime[mStatBucket] = 0;
    }

    As<cILightRigManager>(mLightRigManager.mObject)->Update();
    auto *viewService = As<cITSCameraControllerManager>(mViewService.mObject);
    viewService->Update(elapsed);
    if (cITSCameraGenericController *properties = viewService->GetActiveController()) {
        float value = 0.0f;
        mObjectFadeSet = properties->GetParam(kFadeDistance, reinterpret_cast<uint32_t *>(&mObjectFade.distance)) ? 1 : 0;
        if (mObjectFadeSet) {
            properties->GetParam(kFadeFalloff, reinterpret_cast<uint32_t *>(&mObjectFade.falloff));
            if (properties->GetParam(kFadeAllObjects, reinterpret_cast<uint32_t *>(&value)))
                mObjectFade.allObjects = value > 0.0f;
            if (properties->GetParam(kFadeCineCam, reinterpret_cast<uint32_t *>(&value)))
                mObjectFade.cineCam = value > 0.0f && !mCinematicHiding ? 1 : 0;
        }
        if (As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() == kLotWorld) {
            nGZCompGeom::Vec3 position = properties->GetPosition();
            const uint8_t night = IsNight(&position);
            CarManager()->SetDebugBit(0xbu, night != 0);
            ScopedAddRef<ifaces::cITSWeatherInfo> app(As<ifaces::cITSWeatherInfo>(TSGlobals()->GetWeatherInfo()));
            if (app.p) app.p->SetDaytime(uint32_t(night ^ 1));
        }
    }
    if (mObjectFade.cineCam) UpdateCinematicFade();
    if (mNHoodOccupants.mObject) As<ifaces::cINHoodOccupantManager>(mNHoodOccupants.mObject)->Update();
    if (mNHoodTerrain.mObject) As<cINHoodTerrain>(mNHoodTerrain.mObject)->Update();
    if (mLotRefreshPending) {
        As<cIObjectModule>(mObjectModule.mObject)->RefreshNodes();
        mLotRefreshPending = 0;
    }
    auto *sceneManager = As<cISceneManager>(mSceneManager.mObject);
    sceneManager->UpdateStats();
    auto *configChange = As<ifaces::cITSConfigurationChangeManager>(TSGlobals()->GetConfigurationChangeManager());
    // Slot 20: the configuration manager's render strategy (cTSConfigurationChangeManager::GetRenderStrategy).
    if (void *const strategy = configChange->UnidentifiedSlot20()) static_cast<cITSDisplayListRenderStrategy *>(strategy)->Clear();
    As<cIWallManager>(mWallManager.mObject)->Update();
    As<cIObjectModule>(mObjectModule.mObject)->Show();
    As<cIFloorManager>(mFloorManager.mObject)->Update();
    if (mTerrain.mObject) As<cITerrain>(mTerrain.mObject)->Update();
    if (mRugManager.mObject) As<cIRugManager>(mRugManager.mObject)->Update();
    if (mCurvedPoolManager.mObject) As<cICurvedPoolManager>(mCurvedPoolManager.mObject)->Update();
    if (mTerrainCutoutManager.mObject) As<cITerrainCutoutObjectManager>(mTerrainCutoutManager.mObject)->Update();
    if (mTerrainSnowManager.mObject) As<cITerrainSnowManager>(mTerrainSnowManager.mObject)->Update();
    if (mAwningManager.mObject) As<cIAwningManager>(mAwningManager.mObject)->Update();
    if (mLotImposterDisplay.mObject) As<ifaces::cILotImposterDisplay>(mLotImposterDisplay.mObject)->Refresh();
    As<cILightMapManager>(mLightMapManager.mObject)->Update();
    As<cIFenceManager>(mFenceManager.mObject)->Update();

    if (mPulseLight.mObject) {
        // The pulse: 1 - depth + depth * (sin(2 pi rate t) + 1) / 2, partly in double as the original computes it.
        float phase = Seconds(mStartupWatch.Elapsed());
        phase = phase + phase;
        phase = phase * kPi;
        phase = phase * mPulseRate;
        const float wave = static_cast<float>(std::sin(static_cast<double>(phase))) + kOne;
        const float floor = kOne - mPulseDepth;
        const float pulse =
            static_cast<float>(static_cast<double>(wave) * (static_cast<double>(mPulseDepth) * kHalf) +
                               static_cast<double>(floor));
        auto *pulseLight = As<nGZSceneGraph::cIStandardLight>(mPulseLight.mObject);
        if (pulseLight->GetIntensity() != pulse) pulseLight->SetIntensity(pulse);
    }
    if (cITSEffectsManager *cars = CarManager()) {
        cars->SetCamera(sceneManager->GetViewer());
        cars->UpdateMs(static_cast<uint32_t>(tickDelta), elapsed);
    }
    if (mPoolManager.mObject)
        As<cIPoolManager>(mPoolManager.mObject)->Update(static_cast<float>(static_cast<double>(simElapsed) * kMilliD));
    if (mNHoodAutomata.mObject) As<ifaces::cINHoodAutomata>(mNHoodAutomata.mObject)->Update();
    mLightingManager->Update();
    if (mAssetCollector.mObject) As<ifaces::cITSObjectAssetCollector>(mAssetCollector.mObject)->Update();
    As<cIShadowManager>(mShadowManager.mObject)->Update();
    if (mNhoodRefreshPending) {
        mNhoodRefreshPending = 0;
        RefreshNhoodShaders();
    }
    if (mMaterialReloadDelay > 0 && --mMaterialReloadDelay == 0) ReloadMaterials();
    settings.ReleaseObject();
}

void cTSSGSystem::ReparseChangedFiles()
{
    auto *parser = As<nGZCommandParser::cIFileParser>(mCommandParser.mObject);
    if (parser->IsDirty()) {
        parser->RunFiles();
        ReadLotTunables(parser->GetParser());
    }
    if (As<nGZSceneGraph::cISceneGraphSystem>(mScene.mObject)->GetFileParser()->IsDirty()) RunSceneFiles();
}

void cTSSGSystem::RunSceneFiles() { As<nGZSceneGraph::cISceneGraphSystem>(mScene.mObject)->GetFileParser()->RunFiles(); }

void cTSSGSystem::UpdateCinematicFade()
{
    auto *sceneManager = As<cISceneManager>(mSceneManager.mObject);
    nGZSceneGraph::cIViewerRefNode *camera = sceneManager->GetViewer();
    // The camera's transform: the position, then the rotation (a quaternion) at +0xc.
    nGZSceneGraph::cRigidTransform transform{};
    camera->GetView(&transform, 0u);
    std::memcpy(mCameraPosition, transform.Translation(), sizeof(mCameraPosition));
    float forward[3];
    std::memcpy(forward, kForwardAxis, sizeof(forward));
    simgeom::RotateByQuaternion(forward, transform.Rotation());
    std::memcpy(mCameraDirection, forward, sizeof(mCameraDirection));
    if (As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() == kLotWorld) {
        const uint8_t night = IsNight(mCameraPosition);
        CarManager()->SetDebugBit(0xbu, night != 0);
        ScopedAddRef<ifaces::cITSWeatherInfo> app(As<ifaces::cITSWeatherInfo>(TSGlobals()->GetWeatherInfo()));
        if (app.p) app.p->SetDaytime(uint32_t(night ^ 1));
    }

    nGZSceneGraph::cISceneNode *scene = sceneManager->GetScene();
    Empty(mActorBounds);
    for (cTSSGCinematicActor *it = mCinematicActors.data(), *end = it + mCinematicActors.size(); it != end; ++it) {
        void *actor = it->mObject.mObject;
        if (!actor || !As<cIObject>(actor)->GetOwner() || !As<cIObject>(actor)->GetOwner()->IsAvailable()) continue;
        Box box;
        Empty(box.min);
        ActorBounds(&box, scene, actor);
        // An empty box (a minimum above its maximum) is left out; NaN bounds are not.
        if (!(box.min[0] > box.max[0]) && !(box.min[1] > box.max[1]) && !(box.min[2] > box.max[2])) {
            const float height = box.max[2] - box.min[2];
            box.max[2] = box.max[2] - height * kTopCut;
            box.min[2] = height * kBottomCut + box.min[2];
            const float radius = Length((box.max[0] - box.min[0]) * kHalf32, (box.max[1] - box.min[1]) * kHalf32,
                                        (box.max[2] - box.min[2]) * kHalf32);
            if (radius >= kHalf32 || As<cIObject>(actor)->GetOwner()->ObjectKind() == kSmallActorKind)
                Grow(mActorBounds, &box);
        }
        // The original copies the actor's name into a local string and drops it.
        SGLocalString name;
        if (ActorName(actor)) name.value.mString.assign(ActorName(actor));
    }
    if (mActorBounds[0] > mActorBounds[3] || mActorBounds[1] > mActorBounds[4] || mActorBounds[2] > mActorBounds[5])
        for (float &b : mActorBounds) b = 0.0f;

    float toCentre[3];
    for (int i = 0; i < 3; ++i)
        toCentre[i] = ((mActorBounds[i + 3] - mActorBounds[i]) * kHalf32 + mActorBounds[i]) - mCameraPosition[i];
    mObjectFade.cameraDistance = Dot(toCentre, mCameraDirection);
    if (mObjectFade.cameraDistance <= 0.0f) mObjectFade.cameraDistance = 0.0f;
    const float hx = (mActorBounds[3] - mActorBounds[0]) * kHalf32;
    const float hy = (mActorBounds[4] - mActorBounds[1]) * kHalf32;
    const float hz = (mActorBounds[5] - mActorBounds[2]) * kHalf32;
    const nGZSceneGraph::cViewerRefEntry *view = camera->GetEntry(0u);
    const float radius = Length(hy, hx, hz) * kRadiusShare;
    const float spread = static_cast<float>(std::tan(static_cast<double>(view->mFov * kHalf32))) * mObjectFade.cameraDistance;
    mObjectFade.cameraRatio = radius / spread;
    if (mObjectFade.cameraRatio > kOne) mObjectFade.cameraRatio = 1.0f;
}

} // namespace nTSSG
