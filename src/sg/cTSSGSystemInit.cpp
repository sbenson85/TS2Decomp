// nTSSG::cTSSGSystem: the start-up members (lane IR). See src/sg/cTSSGSystem.h for the layout and what each does.
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemHelpers.h"
#include "sg/cTSSGSystemRefs.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cFileParser.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cITSObjectAssetCollector.h"
#include "rz/ServiceGetters.h" // GetCachedEffectsManager (0xb39000)
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cConfigParserState.h"
#include "sg/cIAnimTarget.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cLODLevels.h"
#include "sg/cLightRigManager.h"
#include "sg/cLightingManager.h"
#include "sg/cSGResource.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cSharedChannel.h"
#include "sg/nTSSGChannelFunction.h"
#include "ts/cTSCatalog.h" // GZStringList
#include "ts/cTSEffectsManager.h" // cITSEffectsManager
#include "world/WorldColliders.h"

#include <bit>
#include <new>

namespace {

// Minimal uniform interface for scene-graph sub-managers whose slot 3 is Init.
class cISubManager : public cIGZUnknown {
public:
    virtual bool Init() = 0; // 3
};

// The property notifier (class 0xac1887e as 0x6bb22f38): AddNotification (slot 4), GetPropertySet (slot 3).
constexpr uint32_t kPropertyClass = 0x0ac1887e;
constexpr uint32_t kPropertyNotifierIid = 0x6bb22f38;

// The option lists (cTSAppCommonImpl slot 5: the files of a search-path option).
constexpr uint32_t kLightRigFiles = 0x4c9f79fd;
constexpr uint32_t kListB4Files = 0x8c9f7a34;
constexpr uint32_t kListB4MoreFiles = 0x2ea751e4;
constexpr uint32_t kSceneFiles = 0xac9f7a5a;
constexpr uint32_t kParserFiles = 0xcc9f7985;

// The names of the render options and the command-line switch (byte-verified against unpacked image).
constexpr char kAssetServerSwitchText[] = "DownloadAssetServer"; // 0xdaee9c, 19 characters
constexpr size_t kAssetServerSwitchLength = 19;
constexpr char kLightBoundsInflateName[] = "lightBoundsInflate"; // 0xdae784

// The boolean (and two uint32) options CreateManagers watches, in its order, with their defaults.
constexpr uint32_t kUint32Option = 0x100; // value field: an AnyUint32 with the low byte
struct Option {
    const char *name;
    uint32_t message;
    uint32_t value; // the boolean's byte, or kUint32Option | the uint32
};
constexpr Option kOptions[] = {
    {"guob", 0x0be33684, 1},                                                    // 0xdae524
    {"simShadows", 0x8be6f77b, 1},                                              // 0xdae52c
    {"objectShadows", 0x8be6f77c, 1},                                           // 0xdae538
    {"renderInsideObjectOnlyOnSelectedSimLevel", 0x2beb0d4c, 0},                // 0xdae548
    {"renderInsideVisibleObjects", 0x8dc9d24a, kUint32Option | 0},              // 0xdae574
    {"animationLOD", 0xabfc20da, 0},                                            // 0xdae590
    {"animationFrameSampling", 0x0c7bfea6, 0},                                  // 0xdae5a0
    {"animationCacheSize", 0x0cdc6794, kUint32Option | 6},                      // 0xdae5b8
    {"animationPermanentCache", 0x0cdc679b, 1},                                 // 0xdae5cc
    {"animationPrediction", 0xccdc9639, 1},                                     // 0xdae5e4
    {"animationBackgroundLoad", 0x4ef8bd75, 1},                                 // 0xdae50c
    {"debugCinematics", 0x2d8812c4, 0},                                         // 0xdae5f8
    {"displayPaths", 0x8c1827f2, 0},                                            // 0xdae608
    {"displayLookAtBoxes", 0xac1827fc, 0},                                      // 0xdae618
    {"displayMissingAnimations", 0x8d9a22c3, 0},                                // 0xdae62c
    {"animationTimerIsMaster", 0x2cea9fb2, 1},                                  // 0xdae648
    {"carsEnabled", 0xcc471cc8, 1},                                             // 0xdae660
    {"carsCompact", 0xec3f494d, 0},                                             // 0xdae66c
    {"lotTerrainCanvas", 0xac730900, 1},                                        // 0xdae678
    {"lotTerrainPaints", 0xac730901, 1},                                        // 0xdae68c
    {"lotWater", 0xac730902, 1},                                                // 0xdae6a0
    {"lotTerrainLighting", 0x4c7ab209, 1},                                      // 0xdae6ac
    {"displayLotImposters", 0x4c60901a, 1},                                     // 0xdae6c0
    {"displayNeighborhoodWater", 0x2cae6756, 1},                                // 0xdae6d4
    {"displayNeighborhoodFlora", 0x6c618b86, 1},                                // 0xdae6f0
    {"displayNeighborhoodRoads", 0x4c618b90, 1},                                // 0xdae70c
    {"displayNeighborhoodRoadsWithModel", 0xac618b98, 1},                       // 0xdae728
    {"displayNeighborhoodProps", 0x0c618ba0, 1},                                // 0xdae74c
};
// Watched without a default (the notifier gets a null value).
constexpr Option kPlainOptions[] = {
    {"lotSkirtSizeIncrease", 0x2f9dc7f9, 0},                // 0xdae4b8
    {"enableLotImpostersInLot", 0x4f9dc80b, 0},             // 0xdae4f4
    {"enableNeighborhoodOccupantsInLot", 0x4f9dc81a, 0},    // 0xdae4d0
};

using nTSSG::VirtualBase;

// The framework (GZCOM, fetched first) gives `ref` the object of `clsid` as `iid`; the old reference is
// released and cleared before the request.
template <class T> bool Acquire(nTSSG::SGRefOf<T> &ref, uint32_t clsid, uint32_t iid)
{
    cIGZCOM *framework = GZCOM();
    if (T *old = ref.Get()) {
        ref.mObject = nullptr;
        As<cIGZUnknown>(old)->Release();
    }
    return static_cast<uint8_t>(framework->GetClassObject(clsid, iid, &ref.mObject)) != 0;
}

// Acquire, then the manager's Init (no null test, as the original).
template <class T> void AcquireAndInit(nTSSG::SGRefOf<T> &ref, uint32_t clsid, uint32_t iid)
{
    Acquire(ref, clsid, iid);
    As<cISubManager>(ref.mObject)->Init();
}

// Assigns `object` to `ref` (AddRef on the new one, Release on the old, nothing when they are the same).
void Assign(nTSSG::SGRef &ref, void *object)
{
    void *old = ref.mObject;
    if (object == old) return;
    if (object) As<cIGZUnknown>(object)->AddRef();
    ref.mObject = object;
    if (old) As<cIGZUnknown>(old)->Release();
}

// ---- the procedural animation builders (0x3a27f0, 0x3a25e0) ----
// The classes they get from the framework (class id, interface id).
constexpr uint32_t kAnimationClass = 0xfb00791d, kAnimationIid = 0x7b007916;
constexpr uint32_t kTrackClass = 0xa9de45ba, kTrackIid = 0xa9de45ae;
constexpr uint32_t kChannelClass = 0xcc3504e1, kChannelIid = 0xac3504d7;
constexpr uint32_t kDriverClass = 0x1b115b24, kDriverIid = 0x1b115b28;
constexpr uint32_t kDriveKey = 0x9b5b3506;      // what the channel's drive (its base's slot 7) is keyed by
constexpr uint32_t kAnimationRate = 0x4efffffe; // the animation's slot 3, a float (2147483520.0f): its bits
// The animations' names and the bones the channels turn (byte-verified against unpacked image).
constexpr char kClockName[] = "clock";              // 0xdbd298
constexpr char kHourHandBone[] = "hourhand_rot";    // 0xdbd2a0
constexpr char kMinuteHandBone[] = "minute_rot";    // 0xdbd2b0
constexpr char kStudioName[] = "casstudio";         // 0xdbd2bc
constexpr char kPlatformBone[] = "platform_rot";    // 0xdbd27c
// The channel kinds (the channel's slot 0).
constexpr uint32_t kHourHandKind = 1, kMinuteHandKind = 0, kPlatformKindFirst = 2, kPlatformKindOther = 3;

// A builder's local reference. Its release goes through the virtual base the class keeps at vbptr kVbptr (entry 1), or to
// the object itself when kVbptr is negative; the framework is fetched before the old reference goes.
template <int kVbptr> struct BuildRef {
    void *p = nullptr;
    static void *Base(void *ptr) { return kVbptr < 0 ? ptr : VirtualBase(ptr, kVbptr, 1); }
    BuildRef() = default;
    BuildRef(const BuildRef &) = delete;
    BuildRef &operator=(const BuildRef &) = delete;
    ~BuildRef()
    {
        if (p) As<cIGZUnknown>(Base(p))->Release();
    }
    void Acquire(uint32_t clsid, uint32_t iid)
    {
        cIGZCOM *framework = GZCOM();
        if (void *old = p) {
            p = nullptr;
            As<cIGZUnknown>(Base(old))->Release();
        }
        framework->GetClassObject(clsid, iid, &p);
    }
    // The virtual base as a pointer (null for no object).
    void *BaseOrNull() const { return p ? Base(p) : nullptr; }
};
using TrackRef = BuildRef<-1>;  // the track: released directly
using ChannelRef = BuildRef<4>; // the rotation channel: vbptr at +4
using DriverRef = BuildRef<0>;  // the driver: vbptr at +0

// The animation (in *out, from the framework) and its track, named `name`.
void StartAnimation(void **out, TrackRef &track, const char *name)
{
    GZCOM()->GetClassObject(kAnimationClass, kAnimationIid, out);
    track.Acquire(kTrackClass, kTrackIid);
    auto *anim = As<nGZSceneDBAnim::cIAnimResource>(*out);
    auto *target = As<nGZSceneDBAnim::cIAnimTarget>(track.p);
    anim->AddTarget(target);
    target->SetKind(1u);
    anim->SetWord0AsFloat(std::bit_cast<float>(kAnimationRate));
    anim->SetRecordField8Bits8To11(2u);
    target->SetName(name);
    anim->SetResourceName(name);
}

// A rotation channel of `kind` turning `bone` (the old channel released).
void StartChannel(ChannelRef &channel, uint32_t kind, const char *bone)
{
    channel.Acquire(kChannelClass, kChannelIid);
    As<nTSSG::cISharedChannelFunction>(channel.p)->SetKind(kind);
    As<nGZSceneDBAnim::cISharedChannel>(ChannelRef::Base(channel.p))->SetName(bone);
}

// The channel driven by the driver (its second virtual base), then added to the track.
void DriveChannel(TrackRef &track, ChannelRef &channel, DriverRef &driver)
{
    void *drive = driver.p ? VirtualBase(driver.p, 0, 2) : nullptr;
    As<nGZSceneDBAnim::cISharedChannel>(ChannelRef::Base(channel.p))->SetTarget(drive, kDriveKey);
    As<nGZSceneDBAnim::cIAnimTarget>(track.p)->AddChannel(
        As<nGZSceneDBAnim::cISharedChannel>(channel.BaseOrNull()));
}

} // namespace

namespace nTSSG {

uint8_t BuildClockAnimation(void **out)
{
    TrackRef track;
    ChannelRef channel;
    DriverRef driver;
    StartAnimation(out, track, kClockName);
    StartChannel(channel, kHourHandKind, kHourHandBone);
    driver.Acquire(kDriverClass, kDriverIid);
    DriveChannel(track, channel, driver);
    StartChannel(channel, kMinuteHandKind, kMinuteHandBone);
    DriveChannel(track, channel, driver);
    return 1;
}

uint8_t BuildPlatformAnimation(bool firstKind, void **out)
{
    TrackRef track;
    ChannelRef channel;
    DriverRef driver;
    StartAnimation(out, track, kStudioName);
    StartChannel(channel, firstKind ? kPlatformKindFirst : kPlatformKindOther, kPlatformBone);
    driver.Acquire(kDriverClass, kDriverIid);
    DriveChannel(track, channel, driver);
    return 1;
}

void cTSSGSystem::CreateOverlay(uint32_t index)
{
    // 0x248c80: the framework is fetched before the old overlay goes.
    cIGZCOM *framework = GZCOM();
    SGRef &ref = mOverlays[index];
    if (void *old = ref.mObject) {
        ref.mObject = nullptr;
        As<cIGZUnknown>(old)->Release();
    }
    framework->GetClassObject(0xac22fa8du, 0xac22fa89u, &ref.mObject);
    if (ref.mObject) As<cISubManager>(ref.mObject)->Init();
}

void cTSSGSystem::ReadLotTunables(void *properties)
{
    nGZSceneGraph::ReadFloatProperty(properties, "AnimSpeedMedium", &mLotTunables[0], nullptr); // 0xdaf038
    nGZSceneGraph::ReadFloatProperty(properties, "AnimSpeedFast", &mLotTunables[1], nullptr);   // 0xdaf048
    nGZSceneGraph::ReadFloatProperty(properties, "AnimSpeedUltra", &mLotTunables[2], nullptr);  // 0xdaf058
}

void cTSSGSystem::AddProceduralAnimation(void *animation, const char *name)
{
    // 0x24a280: the animation's virtual base names it, its key object takes the parsed key, the animation system adds it.
    auto *resource = As<nGZSceneGraph::cISGResource>(VirtualBase(animation, 4, 1));
    resource->AssignAndSubmit(name, nullptr);
    StringKeyParser::Result key{};
    StringKeyParser::ParseKey(&key, name, 0xfb00791du, nullptr);
    cIGZPersistResource *keyed = resource->GetPersistResource();
    keyed->SetKey(reinterpret_cast<const cGZPersistResourceKey &>(key));
    mAnimSystem->AddResident(As<nGZSceneDBAnim::cIAnimResource>(animation));
}

void cTSSGSystem::AddProceduralAnimations()
{
    // 0x248f90: one local reference reused for the three builders; released (through the virtual base) before each
    // rebuild, and at the end without clearing.
    struct Held {
        void *object = nullptr;
        ~Held()
        {
            if (object) As<cIGZUnknown>(VirtualBase(object, 4, 1))->Release();
        }
        void Clear()
        {
            if (void *old = object) {
                object = nullptr;
                As<cIGZUnknown>(VirtualBase(old, 4, 1))->Release();
            }
        }
    } held;
    if (BuildClockAnimation(&held.object))
        AddProceduralAnimation(held.object, "o-proceduralclockkeeptime_anim");        // 0xdae7c0
    held.Clear();
    if (BuildPlatformAnimation(true, &held.object))
        AddProceduralAnimation(held.object, "o-proceduralcasplatformrotatecw_anim");  // 0xdae7e0
    held.Clear();
    if (BuildPlatformAnimation(false, &held.object))
        AddProceduralAnimation(held.object, "o-proceduralcasplatformrotateccw_anim"); // 0xdae808
}

void cTSSGSystem::CreateManagers()
{
    if (mManagersCreated) return;

    // The system service face to the framework, then the cheat and effects-constraint registrations.
    RZFramework()->AddToTick(static_cast<cIGZSystemService *>(this));
    RegisterTSSGCheats();
    world_colliders::RegisterWorldObjects(static_cast<cITSEffectsManager *>(GetCachedEffectsManager()));
    mStartupWatch.Start();
    CreateOverlay(0);
    CreateOverlay(1);
    CreateOverlay(5);
    CreateOverlay(6);
    CreateOverlay(8);

    AcquireAndInit(mLightMapManager, 0x896d0177, 0x696d015c);
    AcquireAndInit(mShadowManager, 0x0bf9c04f, 0xcbf9c006);
    AcquireAndInit(mTerrain, 0x6b3a33c7, 0x6b40d998);
    AcquireAndInit(mFloorManager, 0xe9945f8d, 0xe9945f87);
    AcquireAndInit(mWallManager, 0xe989cf03, 0xe989cefc);
    AcquireAndInit(mFenceManager, 0xeab6b59e, 0xeab6b591);
    AcquireAndInit(mPoolManager, 0xac7486ae, 0x8c748697);
    AcquireAndInit(mLotSkirt, 0xec439394, 0xec439389);
    AcquireAndInit(mRugManager, 0xef5e4e99, 0xef5e4e95);
    AcquireAndInit(mCurvedPoolManager, 0xd16de942, 0xd16de93f);
    AcquireAndInit(mTerrainCutoutManager, 0x31884107, 0x31884104);
    AcquireAndInit(mAwningManager, 0x504d1938, 0x504d1930);
    AcquireAndInit(mSeasonManager, 0xf24e3352, 0x124e335c);
    Acquire(mQueryStrategyManager, 0x4988a36a, 0x6988a371);
    AcquireAndInit(mLightRigManager, 0x696d3daf, 0x696d3da9);

    GZStringList files; // one list for every option: slot 5 empties it before filling
    // The light rigs: the first file that exists.
    appinit::GetAppOptionList(kLightRigFiles, &files, 1, 0, 0xffffffff);
    for (const GZString &file : files) {
        cRZString path(file.c_str());
        if (cRZFile::PathExists(*path.AsInterface())) {
            As<cILightRigManager>(mLightRigManager.mObject)->AddRigFile(path.ToChar());
            break;
        }
    }

    AcquireAndInit(mSceneManager, 0x69512c6d, 0x69512c64);
    AcquireAndInit(mTerrainSnowManager, 0x5224dfdf, 0x5224dfdb);
    AcquireAndInit(mLightingManager, 0x0b390bf7, 0x6b390bfe);
    mLightingManager->LoadLightingFiles();
    Assign(mViewService, GetCachedCameraControllerManager());

    // The +0xb4 object: the first existing file of each of its two lists (LoadConfig, a cRZString of the name).
    for (uint32_t option : {kListB4Files, kListB4MoreFiles}) {
        appinit::GetAppOptionList(option, &files, 1, 0, 0xffffffff);
        for (const GZString &file : files) {
            cRZString path(file.c_str());
            if (cRZFile::PathExists(*path.AsInterface())) {
                cRZString name(path.ToChar());
                As<cITSCameraControllerManager>(mViewService.mObject)->LoadConfig(name.AsInterface());
                break;
            }
        }
    }

    AcquireAndInit(mRoofManager, 0x2b940c24, 0x0b940c0e);
    AcquireAndInit(mLotImposterManager, 0x0bc4a38d, 0x0bc4a393);
    AcquireAndInit(mVideoBroadcastManager, 0x6c4f4a1a, 0x4c4f4a15);
    AcquireAndInit(m3DUIManager, 0x2c9a6255, 0x2c9a6250);
    AddProceduralAnimations();

    // The scene's LOD file loader (GetLODLevels): every existing file of its list, last first.
    if (auto *loader = As<nGZSceneGraph::cISceneGraphSystem>(mScene.mObject)->GetLODLevels()) {
        appinit::GetAppOptionList(kSceneFiles, &files, 1, 0, 0xffffffff);
        for (auto it = files.rbegin(); it != files.rend(); ++it) {
            cRZString path(it->c_str());
            if (cRZFile::PathExists(*path.AsInterface())) {
                cRZString name(path.ToChar());
                loader->LoadFile(name.AsInterface());
            }
        }
    }

    // The command-file parser, its 500-byte target and its files (every existing one, last first).
    Acquire(mCommandParser, 0x5cf9459a, 0x1cf94583);
    cConfigParserState *target = new cConfigParserState;
    if (cConfigParserState *old = mParserTarget; target != old) {
        if (target) static_cast<cIGZUnknown *>(target)->AddRef();
        mParserTarget = target;
        if (old) static_cast<cIGZUnknown *>(old)->Release();
    }
    auto *parser = As<nGZCommandParser::cIFileParser>(mCommandParser.mObject);
    parser->Init();
    parser->SetParser(static_cast<nGZCommandParser::cIBaseParser *>(mParserTarget), 1u);
    appinit::GetAppOptionList(kParserFiles, &files, 1, 0, 0xffffffff);
    for (auto it = files.rbegin(); it != files.rend(); ++it) {
        cRZString path(it->c_str());
        if (cRZFile::PathExists(*path.AsInterface())) parser->AddFile(path.ToChar(), 5u);
    }
    parser->RunFiles();
    ReadLotTunables(parser->GetParser());

    // The render options: watched through the property notifier, each with its default.
    // The notifier is held for the rest of the call and released at its end (0x1cbd79, after the command line and the
    // server string, before the list).
    struct HeldRef {
        ScopedRef ref{nullptr};
        ~HeldRef() { ref.ReleaseObject(); }
    } held;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kPropertyClass, kPropertyNotifierIid, &held.ref.mObject);
    auto *notifier = As<cIGZPropertyManagerString>(held.ref.mObject);
    auto *target8 = static_cast<cIGZMessageTarget2 *>(this);
    for (const Option &o : kOptions) {
        GZServiceString name(o.name);
        if (o.value & kUint32Option) {
            gz::AnyUint32 value(o.value & 0xff);
            notifier->AddNotification(target8, o.message, &name, &value);
        } else {
            gz::AnyBoolean value(uint8_t(o.value));
            notifier->AddNotification(target8, o.message, &name, &value);
        }
    }
    for (const Option &o : kPlainOptions) {
        GZServiceString name(o.name);
        notifier->AddNotification(target8, o.message, &name, nullptr);
    }
    {
        GZServiceString name(kLightBoundsInflateName);
        cIGZPropertySetString *set = notifier->GetPropertySet();
        gz::AnyUint32 value(3);
        set->SetProperty(&name, &value);
    }

    // With the app in debug mode and no asset collector yet, the asset-server switch on the command line names the server
    // the asset collector (got from the framework) is given.
    bool debug = false;
    if (TSGlobals()) debug = TSGlobals()->TestingCheatsEnabled() != 0;
    cRZString server;
    cRZCmdLine commandLine(RZFramework()->CommandLine());
    bool collect = false;
    if (!mAssetCollector.mObject && debug) {
        cRZString name;
        name.mString.assign(kAssetServerSwitchText, kAssetServerSwitchLength);
        collect = commandLine.IsSwitchPresent(*name.AsInterface(), *server.AsInterface(), true);
    }
    if (collect && Acquire(mAssetCollector, 0xeda217dc, 0xeda217d1))
        As<ifaces::cITSObjectAssetCollector>(mAssetCollector.mObject)->WatchDirectory(server.ToChar());
    mManagersCreated = 1;
}

} // namespace nTSSG
