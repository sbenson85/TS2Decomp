// cTSAudioAmbienceSystem: the services and the passes (see the header).
#include "audio/cTSAudioAmbienceSystem.h"

#include "audio/cTSAudioAmbienceLog.h"
#include "audio/cTSAudioAmbienceProperties.h"
#include "audio/cTSAudioListener.h"              // cITSAudioListener
#include "audio/cTSAudioSoundInstanceServices.h" // GetCachedAudioListener
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cITSGameStateController.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StringKeyParser.h"  // LowerCase
#include "ts/cITSGlobals.h"
#include "ts/cTSPersistSystem.h" // CachedFrameworkService

#include <cstdlib>

using namespace audioambience;

namespace {

constexpr uint32_t kZoomPrimitive = 0xac4da0f7; // cTSAudioAmbienceGlobalPrimitiveZoom's class
constexpr uint32_t kLotMode = 0x0bea28c2; // the game state controller's mode on a lot

constexpr uint32_t kSecondsBetweenOnSeconds = 50;
constexpr uint32_t kPassBudget = 500; // of the budget watch's units, per update

// The message types.
enum : uint32_t {
    kMsgReady = 0xb2,
    kMsgLotLoaded = 0xb3,
    kMsgLotUnload = 0xb4,
    kMsgNeighborhoodLoaded = 0xb6,
    kMsgNeighborhoodUnload = 0xb9,
    kMsgListenerMoved = 0x0b8d81d5, // the listener posts it each tick
    kMsgModeEnter = 0x4c3220e7,
    kMsgModeChange = 0xedbeead0,
    kMsgReload = 0xb2b28373,
};

constexpr char kCheatName[] = "ams";
constexpr char kCheatDescription[] = "ambience system cheats.";

constexpr char kSourceFile[] = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioAmbienceSystem.cpp";

cIGZFrameWork *CachedFramework()
{
    void *&framework = CachedFrameworkService();
    if (!framework) framework = RZFramework();
    return static_cast<cIGZFrameWork *>(framework);
}

} // namespace

// ---- construction ---------------------------------------------------------------------------------------------------------

cTSAudioAmbienceSystem::cTSAudioAmbienceSystem() : rz::cRZSystemService(kServiceId, kPriority)
{
    mTickWatch.Construct(3);
    mBudgetWatch.Construct(3);
    for (const uint32_t id : {kMsgNeighborhoodLoaded, kMsgNeighborhoodUnload, kMsgReady, kMsgLotLoaded, kMsgLotUnload,
                              kMsgListenerMoved, kMsgModeEnter, kMsgModeChange, kMsgReload})
        mMessageIds.insert(id);
}

cTSAudioAmbienceSystem::~cTSAudioAmbienceSystem() noexcept = default;

cTSAudioAmbienceSystem *__cdecl cTSAudioAmbienceSystem::Create() { return new cTSAudioAmbienceSystem; }

// ---- cIGZUnknown ----------------------------------------------------------------------------------------------------------

// As cIGZUnknown the system is its message target face.
bool cTSAudioAmbienceSystem::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1) *out = MessageTarget();
    else if (riid == kIid) *out = static_cast<cITSAudioAmbienceSystem *>(this);
    else return rz::cRZSystemService::QueryInterface(riid, out);
    AddRef();
    return true;
}

uint32_t cTSAudioAmbienceSystem::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSAudioAmbienceSystem::Release() { return rz::cRZSystemService::Release(); }

// ---- cITSAudioAmbienceSystem / cIGZSystemService --------------------------------------------------------------------------

bool cTSAudioAmbienceSystem::Init()
{
    GZCOM()->GetClassObject(kZoomPrimitive, cITSAudioAmbienceGlobalPrimitive::kIID, mZoom.AsPPVoid());
    if (!mZoom) return false;
    mScene.Assign(new cTSAudioAmbienceSceneCache);
    if (!mScene->Init()) return false;
    if (!LoadNodeConstants()) return false;
    if (!LoadPrimitiveClassIds()) return false;
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    mTickWatch.Start();
    CachedFramework()->AddSystemService(Service());
    CachedFramework()->AddToTick(Service());
    LoadLayers();
    SetServiceRunning(true);
    return true;
}

bool cTSAudioAmbienceSystem::Shutdown()
{
    SetActive(false);
    CachedFramework()->RemoveFromTick(Service());
    CachedFramework()->RemoveSystemService(Service());
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    if (mScene) {
        mScene->Shutdown();
        mScene.Assign(nullptr);
    }
    ClearLayers();
    ForgetPropertySet(mTuning);
    ForgetPropertySet(mNodeConstants);
    ForgetPropertySet(mPrimitiveClassIds);
    ShutdownPrimitives();
    return true;
}

AudioAmbiencePartitionList *cTSAudioAmbienceSystem::GetActivePartitions() { return mScene->GetActivePartitions(); }

uint32_t cTSAudioAmbienceSystem::GetPrimitiveId(const cRZString *name)
{
    cRZString lowered(*name);
    rzstring::LowerCase(lowered);
    const GZServiceString key(lowered.ToChar());
    if (!mPrimitiveClassIds->HasProperty(&key)) return std::strtoul(lowered.ToChar(), nullptr, 0);
    gz::AnyUint32 id(0);
    mPrimitiveClassIds->GetPropertyValue(&key, &id);
    return id.mValue;
}

bool cTSAudioAmbienceSystem::GetPrimitive(uint32_t id, uint32_t iid, void **out)
{
    for (const auto &primitive : mPrimitives)
        if (primitive->GetId() == id) return primitive->QueryInterface(iid, out);

    cRZAutoRefCount<cITSAudioAmbiencePrimitive> primitive;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(id, cITSAudioAmbiencePrimitive::kIID, primitive.AsPPVoid()))) return false;
    if (!primitive->Init()) {
        Report(kSourceFile, 0x147, AudioLogChannel(), kProblem, "Failed to initialize primitive %08x\n", id);
        return false;
    }
    mPrimitives.push_back(primitive);
    return primitive->QueryInterface(iid, out);
}

float cTSAudioAmbienceSystem::GetRoomScale(uint32_t room)
{
    if (room == 0) return 1.0f;
    const auto tiles = mRoomTileCounts.find(room);
    if (tiles == mRoomTileCounts.end()) return 1.0f;
    return static_cast<float>(tiles->second) / mLargestRoom;
}

bool cTSAudioAmbienceSystem::OnTick(uint32_t)
{
    if (!mActive) return true;
    const uint32_t seconds = mTickWatch.Elapsed() / 1000;
    mTickWatch.Restart();
    Update(seconds);
    mState.seconds += seconds;
    if (mState.seconds > kSecondsBetweenOnSeconds) {
        mState.seconds = 0;
        for (const auto &layer : mLayers) layer->OnSeconds(seconds);
    }
    return true;
}

// ---- messages -------------------------------------------------------------------------------------------------------------

bool cTSAudioAmbienceSystem::DoMessage(void *message)
{
    auto *const standard = static_cast<cIGZMessage2Standard *>(message);
    switch (standard->GetType()) {
    case kMsgReady: return true;
    case kMsgNeighborhoodLoaded: return OnNeighborhoodLoaded(standard);
    case kMsgLotLoaded: return OnLotLoaded(standard);
    case kMsgNeighborhoodUnload:
    case kMsgLotUnload: return OnUnload(standard);
    case kMsgListenerMoved: return OnListenerMoved(standard);
    case kMsgModeEnter: return OnModeEnter(standard);
    case kMsgModeChange: return OnModeChange(standard);
    case kMsgReload: return OnReload(standard);
    default: return false;
    }
}

bool cTSAudioAmbienceSystem::OnUnload(cIGZMessage2Standard *)
{
    SetActive(false);
    mScene->Clear();
    ResetCursors();
    Update(0);
    return true;
}

bool cTSAudioAmbienceSystem::OnNeighborhoodLoaded(cIGZMessage2Standard *)
{
    ResetCursors();
    if (!SetupNeighborhoodPartitions()) return false;
    if (!AddNeighborhoodNodes()) return false;
    LoadCurve(&mNeighborhoodRadiusCurve);
    SetActive(!mLayers.empty());
    return true;
}

bool cTSAudioAmbienceSystem::OnLotLoaded(cIGZMessage2Standard *)
{
    ResetCursors();
    if (!SetupLotPartitions()) return false;
    AddObjectNodes();
    AddTileNodes();
    LoadCurve(&mLotRadiusCurve);
    SetActive(!mLayers.empty());
    return true;
}

bool cTSAudioAmbienceSystem::OnModeEnter(cIGZMessage2Standard *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!message->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    if (standard->GetData1() == 2) Reload();
    return true;
}

bool cTSAudioAmbienceSystem::OnModeChange(cIGZMessage2Standard *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!message->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    if (standard->GetData1() == 0) Reload();
    return true;
}

bool cTSAudioAmbienceSystem::OnReload(cIGZMessage2Standard *)
{
    Reload();
    return true;
}

bool cTSAudioAmbienceSystem::OnListenerMoved(cIGZMessage2Standard *)
{
    nGZCompGeom::Vec3 focus;
    GetCachedAudioListener()->GetFocusPos(&focus.x);
    SetState(&focus, focus.z);
    return true;
}

// ---- cCheatCommand --------------------------------------------------------------------------------------------------------

void cTSAudioAmbienceSystem::Execute(nGZCommandParser::cIArguments *) {}
const char *cTSAudioAmbienceSystem::GetName() { return kCheatName; }
const char *cTSAudioAmbienceSystem::GetDescription() { return kCheatDescription; }

// ---- the passes -----------------------------------------------------------------------------------------------------------

void cTSAudioAmbienceSystem::Update(uint32_t seconds)
{
    if (!mActive) return;
    mBudgetWatch.Restart();
    while (mBudgetWatch.Elapsed() < kPassBudget) {
        if (mLayerCursor == mLayerEnd) {
            // ORIGINAL-BUG: <0x2256ad> with no layers the cursor stays at the list's end, and VisitPartition below is
            // called through it when there is a second partition to visit.
            mLayerCursor = mLayers.begin();
            if (mPartitionCursor == mPartitionEnd) {
                mState.radius = mRadiusCurve.v.Evaluate(mZoom->GetValue());
                AudioAmbiencePartitionList &partitions =
                    *mScene->QueryActivePartitions(&mState.position, mState.minZ, mState.radius);
                mPartitionCursor = partitions.begin();
                mPartitionEnd = partitions.end();
                for (const auto &layer : mLayers) layer->EndPass();
                for (size_t i = 0; i < mPrimitives.size(); ++i) mPrimitives[i]->Update(seconds);
                for (const auto &layer : mLayers) layer->BeginPass(&mState);
                return;
            }
            ++mPartitionCursor;
        }
        if (mPartitionCursor != mPartitionEnd) (*mLayerCursor)->VisitPartition(*mPartitionCursor);
        ++mLayerCursor;
    }
}

void cTSAudioAmbienceSystem::SetActive(bool active)
{
    if (active != mActive)
        for (const auto &layer : mLayers) layer->SetActive(active);
    mActive = active;
}

void cTSAudioAmbienceSystem::ResetCursors()
{
    mLayerCursor = mLayerEnd = mLayers.end();
    mPartitionCursor = mPartitionEnd = mScene->GetActivePartitions()->end();
}

void cTSAudioAmbienceSystem::Reload()
{
    cRZStopwatch watch;
    watch.Construct(3);
    SetActive(false);
    watch.Restart();
    mScene->Clear();
    if (cITSGlobals *const globals = TSGlobals()) {
        ifaces::cITSGameStateController *const gameState = globals->GetGameStateController();
        if (gameState && gameState->GetModeId() == kLotMode) {
            SetupLotPartitions();
            AddObjectNodes();
            AddTileNodes();
        }
    }
    ResetCursors();
    SetActive(true);
    Report(kSourceFile, 0x68c, AmbienceLogChannel(), kDetail, "Rebuilding of ambience scene cache took %d useconds.\n",
           watch.Elapsed());
}

void cTSAudioAmbienceSystem::ClearLayers()
{
    while (!mLayers.empty()) {
        const cRZAutoRefCount<cITSAudioAmbienceLayer> layer = mLayers.front();
        mLayers.pop_front();
        layer->SetActive(false);
        layer->Shutdown();
    }
}

void cTSAudioAmbienceSystem::ShutdownPrimitives()
{
    for (auto &primitive : mPrimitives) {
        primitive->Shutdown();
        primitive.Assign(nullptr);
    }
    mPrimitives.clear();
}

void cTSAudioAmbienceSystem::SetState(const nGZCompGeom::Vec3 *position, float minZ)
{
    mState.position = *position;
    mState.minZ = minZ;
}

void cTSAudioAmbienceSystem::LoadCurve(cRZString *points) { mRadiusCurve.v.ParseFromString(*points); }
