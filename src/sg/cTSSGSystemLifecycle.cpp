// nTSSG::cTSSGSystem: the service's Init and the managers' release (lane IR). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"
#include "sg/cTSConfigMaterialSettings.h"
#include "sg/cTSSGSystemHelpers.h"
#include "sg/cTSSGSystemRefs.h"

#include "game/vtable.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIBaseParser.h"
#include "gz/cSurfaceDX.h"
#include "ifaces/cITSConfigurationChangeManager.h"
#include "ifaces/cITSObjectAssetCollector.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "sg/cConfigParserState.h"
#include "sg/cIAnimManager.h"
#include "sg/cLightingManager.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cTerrain.h"
#include "sg/cTextureManager.h"
#include "sg/cVideoBroadcastManager.h"

#include <type_traits>

namespace {

// Minimal uniform interface for scene-graph sub-managers whose slot 3 is Init and slot 4 is Shutdown.
class cISubManager : public cIGZUnknown {
public:
    virtual bool Init() = 0;     // 3
    virtual bool Shutdown() = 0; // 4
};

// The property notifier (RZFramework slot 5, class 0xac1887e as 0x6bb22f38); slot 6 forgets a message target.
constexpr uint32_t kPropertyClass = 0x0ac1887e;
constexpr uint32_t kPropertyNotifierIid = 0x6bb22f38;
// The graphic system event source Init registers with (service 0x85522803 as 0xa55227bb); slots 8 / 9 Connect / Disconnect.
constexpr uint32_t kHolderClass = 0x85522803;
constexpr uint32_t kHolderIid = 0xa55227bb;

// The expression-function / command registry (0xae8980): its virtual base (table at +4, entry 2) unregisters a name
// through cIBaseParser::UnregisterCommand (slot 5). The eight command names, in UnregisterCommands' order.
constexpr const char *kExpressionFunctionName = "tsNeighborhoodType"; // 0xdaedf4
constexpr const char *kCommandNames[] = {
    "tsIsInNeighborhood", // 0xdae9f4
    "tsEdithShapeColor",  // 0xdaed90
    "tsHasSnow",          // 0xdaea68
    "tsHasHail",          // 0xdaebec
    "tsHasRain",          // 0xdaec58
    "tsFrozenPond",       // 0xdaeb30
    "tsIsCloudy",         // 0xdaeb9c
    "tsSeasonEnum",       // 0xdaead4
};

using nTSSG::VirtualBase;
using nTSSG::DropVirtual;

void Unregister(const char *name)
{
    void *registry = GetMaterialParserCached();
    As<nGZCommandParser::cIBaseParser>(VirtualBase(registry, 4, 2))->UnregisterCommand(name);
}

// Clears the reference, then releases the old object.
template <class T> void Drop(nTSSG::SGRefOf<T> &ref)
{
    if (T *old = ref.Get()) {
        ref.mObject = nullptr;
        As<cIGZUnknown>(old)->Release();
    }
}

// Shutdown, then the drop. `tested`: the original skips both for a null reference; untested, it calls the
// slot on whatever is there.
// ORIGINAL-BUG: 0x24f4e0 (ReleaseManagers) shuts the untested references down with no null test, and CreateManagers
// (0x24d260) does not test the framework's answers: a manager the framework could not give is called through null here.
template <class Iface = cISubManager, class T> void ShutDown(nTSSG::SGRefOf<T> &ref, bool tested)
{
    if (tested && !ref.mObject) return;
    As<Iface>(ref.mObject)->Shutdown();
    Drop(ref);
}

// Assigns `object` to `ref` (AddRef on the new one, Release on the old, nothing when they are the same).
template <class T> void Assign(nTSSG::SGRefOf<T> &ref, std::type_identity_t<T> *object)
{
    T *old = ref.Get();
    if (object == old) return;
    if (object) As<cIGZUnknown>(object)->AddRef();
    ref.mObject = object;
    if (old) As<cIGZUnknown>(old)->Release();
}

} // namespace

namespace nTSSG {

namespace {
// The animation system service's ids.
constexpr uint32_t kAnimSystemClass = 0xbafeed76;
constexpr uint32_t kAnimSystemIid = 0xfafeed6c;
} // namespace

ScopedRef *__fastcall AcquireAnimSystemRef(ScopedRef *holder)
{
    holder->mObject = nullptr;
    if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(kAnimSystemClass, kAnimSystemIid, &holder->mObject);
    return holder;
}

void *__cdecl GetCachedAnimSystem()
{
    void *&cache = AnimSystemCache();
    if (cache == nullptr) {
        ScopedRef ref;
        cache = AcquireAnimSystemRef(&ref)->mObject;
        ref.ReleaseObject();
    }
    return cache;
}

void cTSSGSystem::ReleaseManagers()
{
    if (!mManagersCreated) return;
    mManagersCreated = 0;

    // The notifier is held to the end and released there (ScopedRef::ReleaseObject).
    struct HeldRef {
        ScopedRef ref{nullptr};
        ~HeldRef() { ref.ReleaseObject(); }
    } notifier;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kPropertyClass, kPropertyNotifierIid, &notifier.ref.mObject);
    // ORIGINAL-BUG: the notifier is used without a null test.
    As<cIGZPropertyManagerString>(notifier.ref.mObject)->RemoveAllNotifications(static_cast<cIGZMessageTarget2 *>(this));

    if (mMaterialSettings.mObject) {
        static_cast<cTSConfigMaterialSettings *>(mMaterialSettings.mObject)->Shutdown();
        Drop(mMaterialSettings);
    }
    for (void *object : mHeldObjects)
        if (object) As<cIGZUnknown>(object)->Release();
    mHeldObjects.clear();
    mEntryHandles.clear();

    if (mAnimManager.mObject) {
        const int32_t index = mAnimSystem->IndexOfManager(As<nGZSceneDBAnim::cIAnimManager>(mAnimManager.mObject));
        if (index >= 0) mAnimSystem->RemoveManagerAt(index, true);
        DropVirtual(mAnimManager.mObject, 4);
    }
    DropVirtual(mAnimTimer.mObject, 4);
    Drop(mPulseLight);
    Drop(mScenePartition);
    DropVirtual(mObjectModule.mObject, 4);
    ShutDown<ifaces::cITSObjectAssetCollector>(mAssetCollector, true);
    ShutDown(mCommandParser, false);
    if (cConfigParserState *old = mParserTarget) {
        mParserTarget = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
    Drop(mViewService);
    ShutDown(mLightingManager, false);
    ShutDown(mTerrain, true);
    ShutDown(mNHoodTerrain, true);
    ShutDown<cIVideoBroadcastManager>(mVideoBroadcastManager, true);
    ShutDown(mNHoodOccupants, true);
    ShutDown(mLotImposterDisplay, true);
    ShutDown(mNHoodAutomata, true);

    cTerrain::UnloadTunables();
    As<ifaces::cITSConfigurationChangeManager>(TSGlobals()->GetConfigurationChangeManager())->SetViewer(nullptr);

    ShutDown(mSceneManager, false);
    ShutDown(mLightRigManager, false);
    Drop(mQueryStrategyManager);
    ShutDown(mLotSkirt, true);
    ShutDown(mPoolManager, true);
    ShutDown(mFenceManager, false);
    ShutDown(mWallManager, false);
    ShutDown(mFloorManager, false);
    ShutDown(mLightMapManager, false);
    ShutDown(mShadowManager, false);
    ShutDown(mRoofManager, false);
    ShutDown(mLotImposterManager, false);
    ShutDown(m3DUIManager, false);
    ShutDown(mRugManager, false);
    ShutDown(mCurvedPoolManager, false);
    ShutDown(mTerrainSnowManager, false);
    ShutDown(mTerrainCutoutManager, false);
    ShutDown(mAwningManager, false);
    ShutDown(mSeasonManager, false);
    for (SGRef &overlay : mOverlays) ShutDown(overlay, true);
    Drop(mUnidentified64);

    mLightsSetUp = 0;
    mMaterialReloadDelay = 0;
}

bool cTSSGSystem::Init()
{
    // The message server registers the message face for every id (the walker gets the server itself).
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    Assign(mScene, static_cast<void *>(GetCachedSceneGraphSystem()));
    Assign(mAnimSystem, static_cast<nGZSceneDBAnim::cISceneDBAnimSystem *>(GetCachedAnimSystem()));
    Assign(mPersistService, CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());

    // The holder is released at the end (RZAutoRef::ReleaseObject), also when a call unwinds.
    struct Held {
        RZAutoRef ref{nullptr};
        ~Held() { ref.ReleaseObject(); }
    } holder;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(kHolderClass, kHolderIid, &holder.ref.mObject);
    // ORIGINAL-BUG: the holder is used without a null test.
    auto *behavior = As<nGZEvent::cIAbstractBehavior>(holder.ref.mObject);
    behavior->Connect(0xca7ccbbcu, static_cast<cITSSGSystem *>(this), 0xca7ccbbcu);
    behavior->Connect(0x2b5745f8u, static_cast<cITSSGSystem *>(this), 0x2b5745f8u);
    RegisterUserLightCommand();
    RegisterMaterialParserExtensions();
    RegisterEffectsExpressionFunctions();
    return true;
}

void cTSSGSystem::UnregisterExpressionFunction() { Unregister(kExpressionFunctionName); }

void cTSSGSystem::UnregisterCommands()
{
    for (const char *name : kCommandNames) Unregister(name);
}

bool cTSSGSystem::Shutdown()
{
    UnregisterExpressionFunction();
    UnregisterCommands();
    UnregisterUserLightCommand();
    Drop(mCaptureSurface);
    Drop(mCaptureTile);
    Drop(mScene);
    Drop(mAnimSystem);
    Drop(mPersistService);
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);

    struct Held {
        RZAutoRef ref{nullptr};
        ~Held() { ref.ReleaseObject(); }
    } holder;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(kHolderClass, kHolderIid, &holder.ref.mObject);
    // ORIGINAL-BUG: the holder is used without a null test.
    auto *behavior = As<nGZEvent::cIAbstractBehavior>(holder.ref.mObject);
    behavior->Disconnect(0xca7ccbbcu, static_cast<cITSSGSystem *>(this), 0xca7ccbbcu);
    behavior->Disconnect(0x2b5745f8u, static_cast<cITSSGSystem *>(this), 0x2b5745f8u);
    return true;
}

} // namespace nTSSG
