// nTSSG::cTSSGSystem: the constructor (0x246110) and destructor (0x246f00) (lane KE). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemRefs.h"

#include "gz/cSurfaceDX.h"
#include "sg/cConfigParserState.h"
#include "sg/cLightingManager.h"
#include "sg/cSceneDBAnimSystem.h"

#include <cstring>
#include <limits>
#include <type_traits>

namespace nTSSG {

namespace {

// "No tick yet": the start of a statistics bucket that has not started, and the frame counter's frozen value.
constexpr int32_t kNoTick = int32_t(0x80000100u);
constexpr int32_t kStopwatchMode = 4;
// The default camera position and its forward axis, copied in by the constructor from the image (0x10cc860, zero-filled
// .data nothing writes; 0xff78f4, initialised .data only read). Values checked against the unpacked image.
constexpr float kDefaultCameraPosition[3] = {0.0f, 0.0f, 0.0f};
constexpr float kForwardAxis[3] = {0.0f, 1.0f, 0.0f};

// The messages the system listens to, in the constructor's order.
constexpr uint32_t kMessageIds[] = {0xbb,       0xbc,       0xb2, 0xb3, 0xb4, 0xb5, 0x9a, 0x8d,
                                    0x2b4d1900, 0x2b4d18fb, 0xb8, 0xb9, 0x9d, 0xcf, 0xd0, 0xd4,
                                    0xd3,       0xd7,       0xd8, 0x522ced95, 0xb23b7d6f, 0x925df53f,
                                    0xb23b7d66, 0xd23b7d7c};

// The eight colours slot 78 hands out (the constructor's final values).
constexpr float kColors[8][4] = {
    {0.9f, 1.0f, 0.1f, 0.1f}, {0.9f, 0.5f, 0.5f, 0.5f}, {1.0f, 0.1f, 0.1f, 0.1f}, {1.0f, 0.5f, 0.5f, 0.5f},
    {1.0f, 1.0f, 1.0f, 0.0f}, {0.3f, 1.0f, 1.0f, 0.0f}, {1.0f, 0.3f, 0.3f, 0.3f}, {0.55f, 1.0f, 1.0f, 0.0f},
};

// A plain reference: released when set (through its counted face: the object itself where the system only counts it,
// its interface where the class is known); the field is left as it is.
template <class T> void ReleaseRef(SGRefOf<T> &ref)
{
    if (!ref.mObject) return;
    if constexpr (std::is_void_v<T>) static_cast<cIGZUnknown *>(ref.mObject)->Release();
    else ref->Release();
}
// Several, in the order given.
template <class... T> void ReleaseInOrder(SGRefOf<T> &...refs) { (ReleaseRef(refs), ...); }
template <class... T> void ClearRefs(SGRefOf<T> &...refs) { ((refs.mObject = nullptr), ...); }

} // namespace

cTSSGSystem::cTSSGSystem()
    : mManagersCreated(0), mServiceRunning(0), mMessageIds()
{
    mFrameWatch.Construct(kStopwatchMode);
    mMinFrameTime = 0;
    mAnimClock = 0.0f;
    mStartupWatch.Construct(kStopwatchMode);

    ClearRefs(mScene, mAnimSystem, mPersistService, mUnidentified64, mSceneManager, mWallManager, mFenceManager, mPoolManager,
              mLotSkirt, mFloorManager, mTerrain, mNHoodTerrain, mNHoodOccupants, mVideoBroadcastManager, mLotImposterDisplay,
              mNHoodAutomata, mQueryStrategyManager, mLightRigManager, mLightMapManager, mLightingManager, mShadowManager,
              mAnimManager, mAnimTimer, mViewService, mRoofManager, mLotImposterManager, mObjectModule);
    for (SGRef &overlay : mOverlays) overlay.mObject = nullptr;
    ClearRefs(mRugManager, mCurvedPoolManager, mAwningManager, mSeasonManager, mTerrainCutoutManager, mTerrainSnowManager,
              m3DUIManager, mScenePartition, mCommandParser);
    mParserTarget = nullptr;
    mLotEffects.mObject = nullptr;
    mNhoodEffects.mObject = nullptr;
    mNhoodLocalEffects.mObject = nullptr;
    mUnidentified11C.mObject = nullptr;
    mCinematic = nullptr;
    mCinematicController.mObject = nullptr;
    mCinematicSelection = nullptr;
    // (The five vectors are built empty as members, before this body.)
    mCinematicSaved[0] = 0;
    mCinematicSaved[1] = 4;
    mCinematicSaved[2] = 0;
    mObjectHidingValue = 0;
    mObjectHiding = 0;
    mCinematicHiding = 0;
    mCinematicHeld = 0;
    mCinematicMirrored = 0;
    mCinematicRestore = 100;
    mLotFirstLoadDone = 0;
    mLotRefreshPending = 0;
    mLightsSetUp = 0;
    mWorldLoaded = 0;
    mCaptureSuspended = 0;
    // Render options: the dwords 1 and 0x01010100, then a zero byte (+0x191..+0x193 left alone).
    static constexpr uint8_t kRenderOptions[9] = {1, 0, 0, 0, 0, 1, 1, 1, 0};
    std::memcpy(mRenderOptions, kRenderOptions, sizeof(kRenderOptions));
    mCounter194 = kNoTick;
    mCounter198 = 0;
    for (int bucket = 0; bucket < 10; ++bucket) {
        mStatBucketStart[bucket] = kNoTick;
        mPersistHitsFlagged[bucket] = 0;
        mCacheHits[bucket] = 0;
        mCacheHitsFlagged[bucket] = 0;
        mPersistHits[bucket] = 0;
        mPersistTimeFlagged[bucket] = 0;
        mPersistTime[bucket] = 0;
    }
    mStatBucket = 0;
    mLotTunables[0] = 1.0f;
    mLotTunables[1] = 3.0f;
    mLotTunables[2] = 21.0f;
    mPrerenderFramesLeft = 0;
    mCaptureSurface.mObject = nullptr;
    mCaptureTile.mObject = nullptr;
    std::memcpy(mColors, kColors, sizeof(mColors));
    mPulseDepth = 0.2f;
    mPulseRate = 1.0f;
    mPulseLight.mObject = nullptr;
    mObjectFadeSet = 1;
    mObjectFade.distance = 10.0f;
    mObjectFade.falloff = 4.0f;
    mObjectFade.allObjects = 0;
    mObjectFade.cineCam = 0;
    mObjectFade.cameraDistance = 10.0f;
    mObjectFade.cameraRatio = 0.25f;
    std::memcpy(mCameraPosition, kDefaultCameraPosition, sizeof(mCameraPosition));
    std::memcpy(mCameraDirection, kForwardAxis, sizeof(mCameraDirection));
    for (int axis = 0; axis < 3; ++axis) {
        mActorBounds[axis] = std::numeric_limits<float>::max();
        mActorBounds[axis + 3] = -std::numeric_limits<float>::max();
    }
    mRenderInsideVisibleObjects = 0;
    mNhoodRefreshPending = 0;
    mMaterialReloadDelay = 0;
    mMaterialSettings.mObject = nullptr;
    mAssetCollector.mObject = nullptr;

    for (uint32_t id : kMessageIds) mMessageIds.insert(id);
}

// The members go in reverse order as the original's destructor releases them; the vectors' elements are destroyed in
// their place in that order (their storage is freed by the members' own destructors afterwards). The behaviour template's
// part (0x246bd0) comes last and has nothing to let go of.
cTSSGSystem::~cTSSGSystem()
{
    cTSSGSystem::EndCinematic(1);

    ReleaseRef(mAssetCollector);
    ReleaseRef(mMaterialSettings);
    ReleaseRef(mPulseLight);
    ReleaseRef(mCaptureTile);
    ReleaseRef(mCaptureSurface);
    mEntryHandles.clear();
    for (void *object : mHeldObjects)
        if (object) static_cast<cIGZUnknown *>(object)->Release();
    mHeldObjects.clear();
    mCinematicRefs.clear();
    mCinematicExtras.clear();
    mCinematicActors.clear();
    ReleaseVirtual(mCinematicSelection, 4);
    ReleaseVirtual(mCinematicController.mObject, 4);
    ReleaseVirtual(mCinematic, 4);
    ReleaseRef(mUnidentified11C);
    ReleaseRef(mNhoodLocalEffects);
    ReleaseRef(mNhoodEffects);
    ReleaseRef(mLotEffects);
    if (mParserTarget) static_cast<cIGZUnknown *>(mParserTarget)->Release();
    ReleaseInOrder(mCommandParser, mScenePartition, m3DUIManager, mTerrainSnowManager, mTerrainCutoutManager, mSeasonManager,
                   mAwningManager, mCurvedPoolManager, mRugManager);
    for (int i = 8; i >= 0; --i) ReleaseRef(mOverlays[i]);
    ReleaseVirtual(mObjectModule.mObject, 4);
    ReleaseRef(mLotImposterManager);
    ReleaseRef(mRoofManager);
    ReleaseRef(mViewService);
    ReleaseVirtual(mAnimTimer.mObject, 4);
    ReleaseVirtual(mAnimManager.mObject, 4);
    ReleaseInOrder(mShadowManager, mLightingManager, mLightMapManager, mLightRigManager, mQueryStrategyManager, mNHoodAutomata,
                   mLotImposterDisplay, mVideoBroadcastManager, mNHoodOccupants, mNHoodTerrain, mTerrain, mFloorManager, mLotSkirt,
                   mPoolManager, mFenceManager, mWallManager, mSceneManager, mUnidentified64, mPersistService, mAnimSystem, mScene);
    // The stopwatches have nothing to destroy; the message ids go with their member.
}

} // namespace nTSSG
