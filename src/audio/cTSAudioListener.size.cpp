// cTSAudioListener: the whole class in the standalone shape (src/audio/cTSAudioListener.h).
#include "audio/cTSAudioListener.h"

#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundManager.h" // SoundDefaults::GetFloat
#include "compgeom/Frames.h"            // FrameMath
#include "compgeom/Linear3.h"           // cRay3
#include "game/vtable.h"
#include "gz/cArguments.h"              // nGZCommandParser::cIArguments
#include "gz/cGZMessageServer2.h"       // cIGZMessageServer2
#include "gz/cGZPersistResource.h"      // cIGZPersistResource
#include "gz/cGZSndEaRenderer.h"        // cIGZSnd3DListenerEx
#include "gz/cGZSndSys.h"               // cIGZSndSys
#include "gz/cIGZPropertySet.h"         // GZServiceString
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h"            // MessageIdSet
#include "rz/MiscHelpersA.h"            // cRZStd
#include "rz/MiscHelpersB.h"            // MessageIdSet
#include "rz/RZMessageServer.h"
#include "rz/RZTextParse.h"
#include "rz/Singleton_20ddfb.h"        // RZFramework, TSGlobals
#include "rz/StaticGetters2.h"          // GetGameStateController
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRefCount.h"             // RZAtomicAdd
#include "sg/SGNodeInterfaces.h"        // cISceneNode, cITransformNode, cRigidTransform
#include "sg/SgSystemService.h"         // GetCachedStateService, GetCachedSceneManager
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cSceneManager.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "sg/cTSCameraSmoothValue.h"
#include "sg/cViewerRefNodeBaseImpl.h"  // cViewerTargetSize
#include "ts/cTSCatalog.h"              // ProductRef
#include "ts/cTSPersistSystem.h"        // ts2_rva_10f5194, cached framework
#include "world/WorldHeights.h"         // WithLevelOfGround
#include "world/WorldService.h"         // GetWorldDB
#include "world/WorldTileMath.h"        // FixedToPosition, PositionToTileQuadrant, QuadrantCentre
#include "world/cPartitionManager.h"    // cIPartitionManager

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

constexpr const char *kSourceFile = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioListener.cpp";
constexpr const char *kCheatName = "listener";
constexpr const char *kCheatDescription = "Audio listener cheat command";
constexpr const char *kLerpArgName = "plerp";
constexpr const char *kSlerpArgName = "slerp";
constexpr const char *kLerpFailFmt = "Cheat command failed: lerp <steps> <minstepsize>\n";
constexpr const char *kLerpSetFmt = "Cheat command: Set lerp steps(%d) minchange(%.2f)\n";
constexpr const char *kTuningFailFmt = "Failed to load listener tuning property set.\n";
constexpr const char *kRoomLevelFmt = "Room(%d) Level(%d)\n";
constexpr const char *kListenerPosFmt = "Listener: %.2f, %.2f, %.2f\n";

constexpr uint32_t kLotModeId = 0x0bea28c2;

// Log line helper: cRZStd(8, source file, line) followed by Report(channel, level, format, ...).
template <class... A> void Log(const char *channel, uint32_t level, uint32_t line, const char *format, A... args)
{
    cRZStd log(8, kSourceFile, line);
    cRZStd *const report = &log;
    report->Report(channel, level, format, args...);
}

// The framework service cached at 0x10f5194 (0x211051: filled from RZFramework the first time).
void *CachedFramework()
{
    void *&framework = ts2_rva_10f5194;
    if (!framework) framework = RZFramework();
    return framework;
}

// The service object's slot 5 into a reference released at scope end: the 37-byte getters 0x20db69 (the persist resource
// manager, class 0x056b906e, iid 0x656b8efc) and 0x20db8e (the sound renderer, 0x23cecba0 / 0x106077d2).
struct ServiceRef {
    void *p = nullptr;
    ServiceRef(uint32_t id, uint32_t iid)
    {
        if (cIGZFrameWork *const service = RZFramework()) service->GetSystemService(id, iid, &p);
    }
    ServiceRef(const ServiceRef &) = delete;
    ServiceRef &operator=(const ServiceRef &) = delete;
    ~ServiceRef()
    {
        if (p) static_cast<cIGZUnknown *>(p)->Release();
    }
};

constexpr uint32_t kResourceManagerId = 0x056b906e, kResourceManagerIid = 0x656b8efc;
constexpr uint32_t kRendererId = 0x23cecba0, kRendererIid = 0x106077d2;
constexpr uint32_t kResourceIid = 0x4bb0d269;        // the tuning property set
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
constexpr uint32_t kResourceType = 0xebfee33f, kResourceGroup = 0x4c1940c5;

// The message types (DoMessage) and the listener event with its keys.
enum : uint32_t { kMsgLoadLot = 0xb3, kMsgLoadScene = 0xb6, kMsgDirty = 0xece20be8 };
constexpr uint32_t kListenerEvent = 0x0b8d81d5;
enum : uint32_t { kPrimaryKey = 0x8bd87d9f, kForwardKey = 0x6bd87da2, kUpKey = 0xabd87da5, kCameraPosKey = 0x6d9e30f4 };

// Tuning defaults (.rdata floats in the original).
constexpr float kDefaultHeightScale = 0.25f;
constexpr float kDefaultRolloff = 1.8f;
constexpr float kDefaultPrimarySteps = 5.0f;
constexpr float kDefaultMinChange = 0.01f;
constexpr float kDefaultSecondarySteps = 10.0f;
constexpr float kDefaultMinHeight = 2.0f;

// The smoothed point matches cTSCameraSmoothVec3's layout (sg/cTSCameraSmoothValue.h).
static_assert(sizeof(cTSAudioListener::SmoothedPoint) == sizeof(cTSCameraSmoothVec3));
static_assert(offsetof(cTSAudioListener::SmoothedPoint, current) == offsetof(cTSCameraSmoothVec3, mCurrent));
static_assert(offsetof(cTSAudioListener::SmoothedPoint, target) == offsetof(cTSCameraSmoothVec3, mTarget));
static_assert(offsetof(cTSAudioListener::SmoothedPoint, placed) == offsetof(cTSCameraSmoothVec3, mStarted));
static_assert(offsetof(cTSAudioListener::SmoothedPoint, minChange) == offsetof(cTSCameraSmoothVec3, mMinChange));

void Step(cTSAudioListener::SmoothedPoint *point, uint32_t elapsed)
{
    reinterpret_cast<cTSCameraSmoothVec3 *>(point)->Step(elapsed); // 0x98ba40
}

void CellToWorldPosition(cTSAudioListener::Vector3 *out, const void *cell, int32_t level)
{
    worldmath::FixedToPosition(reinterpret_cast<float *>(out), static_cast<const int32_t *>(cell), level); // 0x7dcc00
}

nTSSG::cITSSGSystem *StateService() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }
void *MessageServer() { return GetCachedMessageServer(); }
double ReadNumber(const char *text) { return rztext::ParseDouble(text); }

cTSAudioListener::Vector3 LoadVector3(const float v[3]) { return {v[0], v[1], v[2]}; }

// Maps IEEE 754 float bits to a monotonic 32-bit two's complement order (+0.0f and -0.0f both map to 0).
uint32_t OrderedFloatBits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    const uint32_t sign = bits >> 31;
    const uint32_t mask = (0u - sign) >> 1;
    return (bits ^ mask) + sign;
}

bool NearlyEqualBits(float a, float b)
{
    const int32_t diff = static_cast<int32_t>(OrderedFloatBits(a) - OrderedFloatBits(b));
    return diff >= -32 && diff <= 31;
}

float NegateSignBit(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    bits ^= 0x80000000u;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

bool TransformMatchesLast(const cTSAudioListener &self, const nGZSceneGraph::cRigidTransform &xf)
{
    if (self.mDirty) return false;
    if (!NearlyEqualBits(self.mLastPos.x, xf.mValues[0]) ||
        !NearlyEqualBits(self.mLastPos.y, xf.mValues[1]) ||
        !NearlyEqualBits(self.mLastPos.z, xf.mValues[2]))
        return false;
    const float *const q = xf.Rotation();
    if (NearlyEqualBits(self.mLastRot[0], q[0]) && NearlyEqualBits(self.mLastRot[1], q[1]) &&
        NearlyEqualBits(self.mLastRot[2], q[2]) && NearlyEqualBits(self.mLastRot[3], q[3]))
        return true;
    return NearlyEqualBits(self.mLastRot[0], NegateSignBit(q[0])) &&
           NearlyEqualBits(self.mLastRot[1], NegateSignBit(q[1])) &&
           NearlyEqualBits(self.mLastRot[2], NegateSignBit(q[2])) &&
           NearlyEqualBits(self.mLastRot[3], NegateSignBit(q[3]));
}

cTSAudioListener::Vector3 Normalize(const nGZCompGeom::Vec3 &v)
{
    const double lenSq = static_cast<double>(v.x * v.x + v.y * v.y + v.z * v.z);
    const float invLen = 1.0f / static_cast<float>(std::sqrt(lenSq));
    return {v.x * invLen, v.y * invLen, v.z * invLen};
}

void QueryRoomAndLevel(const cTSAudioListener::Vector3 &pos, int32_t &outRoom, uint32_t &outLevel)
{
    if (As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() != kLotModeId) return;
    nTSWorld::WorldPoint withLevel;
    worldheights::WithLevelOfGround(&withLevel, &pos.x);
    worldmath::TileQuadrant quad;
    worldmath::PositionToTileQuadrant(&quad, reinterpret_cast<const float *>(&withLevel));
    float centre[3];
    worldmath::QuadrantCentre(centre, &quad);
    nTSWorld::cIWorldDB *const worldDb = worldsvc::GetWorldDB();
    nTSWorld::cIPartitionManager *const partitions = worldDb->GetPartitions();
    const int16_t room = partitions->GetRoomAtPosition(centre, 0, true);
    outRoom = static_cast<int32_t>(room);
    if (room == 0) {
        outLevel = 0;
    } else {
        std::memcpy(&outLevel, &centre[2], sizeof(outLevel));
    }
}

// Holds the listener's lock (its slots 1 / 2) for the scope.
struct Locked {
    cRZCriticalSection &lock;
    explicit Locked(cRZCriticalSection &l) : lock(l) { lock.Lock(); }
    Locked(const Locked &) = delete;
    Locked &operator=(const Locked &) = delete;
    ~Locked() { lock.Unlock(); }
};

int32_t MarginPixels(uint32_t percent, int32_t extent)
{
    return static_cast<int32_t>(percent * static_cast<uint32_t>(extent)) / 100;
}

} // namespace

// ---- construction ----

// 0x210b4d (431 B): the members in order (the never-written bytes stay), then the message ids.
cTSAudioListener::cTSAudioListener()
{
    mForward = LoadVector3(ts2_rva_ff394c);
    mUp = LoadVector3(ts2_rva_ff3958);
    for (SmoothedPoint *point : {&mPrimary, &mSecondary}) {
        point->steps = 10;
        point->minChangeSq = 0;
        point->minChange = 0;
        point->current = {};
        point->target = {};
        point->placed = 0;
    }
    mSecondaryPlaced = 0;
    mSnap = 1;
    mTickWatch.Construct(4);
    mLastPos = LoadVector3(ts2_rva_10cc430);
    for (uint32_t id : {uint32_t(kMsgLoadScene), uint32_t(kMsgLoadLot), uint32_t(kMsgDirty)}) mMessageIds.insert(id);
}

// 0x210d39: the members in reverse order (the tuning set first, the renderer last).
cTSAudioListener::~cTSAudioListener() noexcept = default;

// 0x211065.
cTSAudioListener *__cdecl cTSAudioListener::Create() { return new cTSAudioListener; }

cTSAudioListener *__fastcall cTSAudioListenerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSAudioListener;
}

// ---- cIGZUnknown ----

// 0x211865: 1 and cITSAudioListener -> this, cIGZMessageTarget2 -> +8; counted through the primary face's AddRef.
bool cTSAudioListener::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == cITSAudioListener::kIid) *out = static_cast<cITSAudioListener *>(this);
    else if (riid == kMessageTargetIid) *out = MessageTarget();
    else return false;
    static_cast<cITSAudioListener *>(this)->AddRef();
    return true;
}

// 0x210e34: the interlocked count's new value.
uint32_t cTSAudioListener::AddRef() { return static_cast<uint32_t>(RZAtomicAdd(&mRefs, 1)); }

// 0x211c9d: above 1, one less (the new value); at 1 or below, deleted (the +0xc face's slot 9), 0.
uint32_t cTSAudioListener::Release()
{
    if (static_cast<uint32_t>(mRefs) > 1) return static_cast<uint32_t>(RZAtomicAdd(&mRefs, -1));
    delete this;
    return 0;
}

// ---- cITSAudioListener / cIGZSystemService ----

// 0x2112ee (220 B): the tuning, the tick watch started; with a sound renderer: held, its rolloff face given the rolloff,
// the message ids, the service and its tick registered, the service running. Always true.
bool cTSAudioListener::Init()
{
    LoadTuning();
    mTickWatch.Start();
    ServiceRef renderer(kRendererId, kRendererIid);
    if (renderer.p) {
        mRenderer.Assign(static_cast<cIGZUnknown *>(renderer.p));
        AudioRef rolloff;
        mRenderer.Get()->QueryInterface(cIGZSnd3DListenerEx::kIid, rolloff.AsPPVoid());
        // ORIGINAL-BUG: the face is used unchecked; a renderer without it faults here.
        As<cIGZSnd3DListenerEx>(rolloff.Get())->SetAllFactors(mRolloff);
        mMessageIds.AddNotifications(MessageTarget(), nullptr);
        cIGZSystemService *const service = Service();
        As<ifaces::cIGZFrameWork>(CachedFramework())->AddSystemService(As<ifaces::cIGZSystemService>(service));
        As<ifaces::cIGZFrameWork>(CachedFramework())->AddToTick(As<ifaces::cIGZSystemService>(service));
        service->SetServiceRunning(true);
    }
    return true;
}

// 0x211d4d: the service and its tick unregistered, the message ids dropped, the renderer released. Always true.
bool cTSAudioListener::Shutdown()
{
    cIGZSystemService *const service = Service();
    As<ifaces::cIGZFrameWork>(CachedFramework())->RemoveFromTick(As<ifaces::cIGZSystemService>(service));
    As<ifaces::cIGZFrameWork>(CachedFramework())->RemoveSystemService(As<ifaces::cIGZSystemService>(service));
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    mRenderer.Assign(nullptr);
    return true;
}

// 0x2111dc .. 0x2113e7: copies under the lock.
void cTSAudioListener::GetFocusPos(float *out)
{
    Locked held(mLock);
    *reinterpret_cast<Vector3 *>(out) = mFocusPos;
}

bool cTSAudioListener::GetPrimary(float *out)
{
    Locked held(mLock);
    *reinterpret_cast<Vector3 *>(out) = mPrimary.current;
    return true;
}

bool cTSAudioListener::GetPrimaryAndForward(float *point, float *fwd)
{
    Locked held(mLock);
    *reinterpret_cast<Vector3 *>(point) = mPrimary.current;
    *reinterpret_cast<Vector3 *>(fwd) = mForward;
    return true;
}

bool cTSAudioListener::GetSecondary(float *out)
{
    Locked held(mLock);
    *reinterpret_cast<Vector3 *>(out) = mSecondary.current;
    return true;
}

bool cTSAudioListener::GetPoints(float *primary, float *secondary)
{
    Locked held(mLock);
    *reinterpret_cast<Vector3 *>(primary) = mPrimary.current;
    *reinterpret_cast<Vector3 *>(secondary) = mSecondary.current;
    return true;
}

bool cTSAudioListener::GetCameraPos(float *out)
{
    Locked held(mLock);
    *reinterpret_cast<Vector3 *>(out) = mCameraPos;
    return true;
}

bool cTSAudioListener::GetCameraPosAndForward(float *pos, float *fwd)
{
    Locked held(mLock);
    *reinterpret_cast<Vector3 *>(pos) = mCameraPos;
    *reinterpret_cast<Vector3 *>(fwd) = mForward;
    return true;
}

int32_t cTSAudioListener::GetRoom()
{
    Locked held(mLock);
    return mRoom;
}

uint32_t cTSAudioListener::GetLevel()
{
    Locked held(mLock);
    return mLevel;
}

// 0x211469 (+4 face slot 10, 1020 B): the world update; with a renderer, under the lock: the tick watch's time (the watch
// restarted), the points' targets from the active object (the app's slot 26, its slot 39): its cell's world position, or
// the primary point when that is off the screen's margins (the view's slot 142 against its size, slot 110) or there is no
// object; a requested snap; both points stepped. Then the listener event (both points' data, +0x3c, +0x48, +0x30) to the
// renderer (its slot 12) and a message of the event's id to the message server. Always true.
bool cTSAudioListener::OnTick(uint32_t)
{
    UpdateWorld();
    if (!mRenderer) return true;
    mLock.Lock();
    const uint32_t elapsed = mTickWatch.Elapsed();
    mTickWatch.Restart();
    if (auto *const world = static_cast<ifaces::GscObjectTable *>(TSGlobals()->GetObjectTable())) {
        ifaces::cITSPerson *const active = world->GetSelectedPerson();
        if (active) As<cIGZUnknown>(active)->AddRef();
        if (active) {
            void *const placed = reinterpret_cast<void *>(active->GetSimObject());
            void *const located = reinterpret_cast<void *>(active->GetSimObject());
            const int16_t level = As<ifaces::cTSObject>(placed)->GetCategory();
            const void *const cell = As<ifaces::cTSObject>(located)->GetFixedPosition();
            Vector3 position;
            CellToWorldPosition(&position, cell, level);
            if (!mSecondaryPlaced) {
                mSecondaryPlaced = 1;
                mSecondary.current = position;
            }
            nTSSG::cITSSGSystem *const state = StateService();
            if (state) state->AddRef();
            auto *const sceneMgr = static_cast<nTSSG::cISceneManager *>(state->GetSceneManager());
            nGZSceneGraph::cIViewerRefNode *const view = sceneMgr->GetViewer();
            nGZSceneGraph::cViewerTargetSize size;
            const int32_t width = static_cast<int32_t>(view->GetTargetSize(&size)->mWidth);
            const int32_t height = static_cast<int32_t>(view->GetTargetSize(&size)->mHeight);
            const int32_t top = MarginPixels(ts2_rva_10cc418, height);
            const int32_t right = width - MarginPixels(ts2_rva_10cc41c, width);
            const int32_t bottom = height - MarginPixels(ts2_rva_10cc420, height);
            Vector3 screen;
            view->WorldToScreen(&screen.x, &position.x, 0u);
            const int32_t left = MarginPixels(ts2_rva_10cc414, width);
            if (static_cast<float>(left) > screen.x || screen.x > static_cast<float>(right) ||
                static_cast<float>(top) > screen.y || screen.y > static_cast<float>(bottom))
                position = mPrimary.current;
            mSecondary.target = position;
            if (!mSecondary.placed) {
                mSecondary.placed = 1;
                mSecondary.current = position;
            }
            if (state) state->Release();
        } else {
            const Vector3 position = mPrimary.current;
            mSecondary.target = position;
            if (!mSecondary.placed) {
                mSecondary.placed = 1;
                mSecondary.current = position;
            }
        }
        if (active) As<cIGZUnknown>(active)->Release();
    }
    if (mSnap) {
        mSnap = 0;
        mSecondary.current = mSecondary.target;
        mPrimary.current = mPrimary.target;
    }
    Step(&mPrimary, elapsed);
    Step(&mSecondary, elapsed);
    const Vector3 fwd = mForward, up = mUp, primary = mPrimary.current, camPos = mCameraPos;
    mLock.Unlock();

    cITSAudioEvent *const event = new cTSAudioEvent(kListenerEvent);
    if (event) event->AddRef();
    event->SetVector3(kPrimaryKey, &primary.x);
    event->SetVector3(kForwardKey, &fwd.x);
    event->SetVector3(kUpKey, &up.x);
    event->SetVector3(kCameraPosKey, &camPos.x);
    As<cIGZSndSys>(mRenderer.Get())->QueueEvent(event);

    cRZMessage2Standard *const message = new cRZMessage2Standard;
    if (message) message->AddRef();
    message->SetType(kListenerEvent);
    As<cIGZMessageServer2>(MessageServer())->MessagePost(message, false);
    if (message) message->Release();
    if (event) event->Release();
    return true;
}

// ---- cIGZMessageTarget2 ----

// 0x210e60: the load / lot messages mark the listener dirty and request a snap, 0xece20be8 marks it dirty. False (al).
bool cTSAudioListener::DoMessage(void *message)
{
    const uint32_t id = As<ifaces::cIGZMessage2Standard>(message)->GetType();
    if (id == kMsgLoadLot || id == kMsgLoadScene) {
        mDirty = 1;
        RequestSnap();
    } else if (id == kMsgDirty) {
        mDirty = 1;
    }
    return false;
}

void cTSAudioListener::RequestSnap() { mSnap = 1; }

// ---- cCheatCommand ----

// 0x210e9f: "plerp <steps> <minstepsize>" and "slerp" with the same arguments both set the secondary point's steps and
// minimum change (logged); a wrong argument count is logged.
void cTSAudioListener::Execute(nGZCommandParser::cIArguments *args)
{
    constexpr const char *kNames[2] = {kLerpArgName, kSlerpArgName};
    constexpr uint32_t kSetLines[2] = {0x24b, 0x25d}, kFailLines[2] = {0x243, 0x255};
    uint32_t count = 0;
    for (int i = 0; i < 2; ++i) {
        const char *const *const values = args->TakeSwitchArguments(kNames[i], &count, 2u, 0x7fffffffu);
        if (values && count == 2) {
            const uint32_t steps = static_cast<uint32_t>(std::strtoul(values[0], nullptr, 0));
            const float minChange = static_cast<float>(ReadNumber(values[1]));
            mSecondary.steps = static_cast<int32_t>(steps);
            mSecondary.minChange = minChange;
            mSecondary.minChangeSq = minChange * minChange;
            Log(ts2_rva_ff5f10, 2u, kSetLines[i], kLerpSetFmt, steps, static_cast<double>(minChange));
        } else {
            Log(ts2_rva_ff5f10, 2u, kFailLines[i], kLerpFailFmt);
        }
    }
}

const char *cTSAudioListener::GetName() { return kCheatName; }
const char *cTSAudioListener::GetDescription() { return kCheatDescription; }

// ---- members ----

// 0x2118bd (992 B): without a persist resource manager nothing. A held tuning set is forgotten by the manager (by its key)
// and released; the set (type 0xebfee33f, group 0x4c1940c5, the instance words 10cc428 / 10cc42c) loaded into +0x110
// (a failure is logged and ends it); then the values, each with its default when the set lacks it.
void cTSAudioListener::LoadTuning()
{
    ServiceRef manager(kResourceManagerId, kResourceManagerIid);
    if (!manager.p) return;
    if (mTuning) {
        ServiceRef forgetter(kResourceManagerId, kResourceManagerIid);
        if (forgetter.p) {
            AudioRef persist;
            if (mTuning.Get()->QueryInterface(kPersistResourceIid, persist.AsPPVoid())) {
                const cGZPersistResourceKey k = static_cast<cIGZPersistResource *>(persist.Get())->GetKey();
                As<ifaces::cIGZPersistResourceManager>(forgetter.p)->ForgetResource(&k);
            }
        }
    }
    mTuning.Assign(nullptr);
    const uint32_t key[4] = {kResourceType, kResourceGroup, ts2_rva_10cc428, ts2_rva_10cc42c};
    if (!As<ifaces::cIGZPersistResourceManager>(manager.p)->GetResource(key, kResourceIid, mTuning.AsPPVoid(), 0, 0)) {
        Log(ts2_rva_ff5f10, 2u, 0x273, kTuningFailFmt);
        return;
    }
    const auto value = [this](const char *keyName, float fallback) {
        const GZServiceString name(keyName);
        return SoundDefaults::GetFloat(mTuning.Get(), &name, fallback);
    };
    mHeightScale = value("listenerheightscale", kDefaultHeightScale);
    mRolloff = value("rolloff", kDefaultRolloff);
    mPrimary.steps = static_cast<int32_t>(static_cast<int64_t>(value("primarylistenersteps", kDefaultPrimarySteps)));
    mPrimary.minChange = value("primarylistenerminchange", kDefaultMinChange);
    mPrimary.minChangeSq = mPrimary.minChange * mPrimary.minChange;
    mSecondary.steps = static_cast<int32_t>(static_cast<int64_t>(value("secondarylistenersteps", kDefaultSecondarySteps)));
    mSecondary.minChange = value("secondarylistenerminchange", kDefaultMinChange);
    mSecondary.minChangeSq = mSecondary.minChange * mSecondary.minChange;
    mMinHeight = value("listenerminheight", kDefaultMinHeight);
    mCameraOffset = value("listenertocameraoffset", 0.0f);
}

// 0x211dce (256 B): dispatches to camera-focused update when active controller implements cITSCameraSmoothSims1Controller,
// else to viewer-only update.
void cTSAudioListener::UpdateWorld()
{
    nTSSG::cITSSGSystem *const state = StateService();
    if (!state) return;
    void *const viewSvc = StateService()->GetViewService();
    if (!viewSvc) return;
    ProductRef active;
    active.Assign(As<cITSCameraControllerManager>(StateService()->GetViewService())->GetActiveController());
    if (!active.Get()) return;
    void *zoomCamRaw = nullptr;
    auto *const controller = reinterpret_cast<cITSCameraGenericController *>(active.Get());
    const bool hasZoom =
        static_cast<cIGZUnknown *>(controller)->QueryInterface(cITSCameraSmoothSims1Controller::kIid, &zoomCamRaw);
    auto *const zoomCam = static_cast<cITSCameraSmoothSims1Controller *>(zoomCamRaw);
    if (hasZoom) {
        UpdateWorldWithCamera(zoomCam);
    } else {
        UpdateWorldFromViewer();
    }
    if (zoomCam) static_cast<cIGZUnknown *>(zoomCam)->Release();
}

// 0x211ece (1645 B): places listener from the active viewer node when the active camera is not a Sims 1 smooth camera.
void cTSAudioListener::UpdateWorldFromViewer()
{
    if (!StateService()) return;
    if (!StateService()->GetSceneManager()) return;
    if (!static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager())->GetViewer()) return;
    auto *const sceneMgr = static_cast<nTSSG::cISceneManager *>(StateService()->GetSceneManager());
    nGZSceneGraph::cIViewerRefNode *const view = sceneMgr->GetViewer();
    nGZSceneGraph::cRigidTransform viewBuf;
    const nGZSceneGraph::cRigidTransform *const viewXf = view->GetView(&viewBuf, 0);

    nGZCompGeom::FrameMath frame{};
    frame.mFlags = 1;
    frame.mOffset[0] = viewXf->mValues[0];
    frame.mOffset[1] = viewXf->mValues[1];
    frame.mOffset[2] = viewXf->mValues[2];
    frame.SetRotation(viewXf->Rotation());

    const nGZCompGeom::Vec3 baseFwd{ts2_rva_ff394c[0], ts2_rva_ff394c[1], ts2_rva_ff394c[2]};
    const nGZCompGeom::Vec3 baseUp{ts2_rva_ff3958[0], ts2_rva_ff3958[1], ts2_rva_ff3958[2]};
    nGZCompGeom::Vec3 transformedFwd;
    frame.VectorTo(&transformedFwd, &baseFwd);
    const Vector3 forward = Normalize(transformedFwd);
    nGZCompGeom::Vec3 transformedUp;
    frame.VectorTo(&transformedUp, &baseUp);
    const Vector3 up = Normalize(transformedUp);
    const Vector3 camPos{frame.mOffset[0], frame.mOffset[1], frame.mOffset[2]};

    auto *const viewNode = static_cast<nGZSceneGraph::cITransformNode *>(view);
    if (!mDirty) {
        const nGZSceneGraph::cRigidTransform currentXf = viewNode->GetLocalTransform();
        if (TransformMatchesLast(*this, currentXf)) return;
    }

    const nGZSceneGraph::cRigidTransform stored = viewNode->GetLocalTransform();
    mLastPos = {stored.mValues[0], stored.mValues[1], stored.mValues[2]};
    std::memcpy(mLastRot, stored.Rotation(), sizeof(mLastRot));
    mDirty = 0;

    int32_t room = 0;
    uint32_t level = 0;
    QueryRoomAndLevel(camPos, room, level);

    Locked held(mLock);
    mRoom = room;
    mLevel = level;
    mCameraPos = camPos;
    mForward = forward;
    mUp = up;
    mFocusPos = camPos;
    mPrimary.target = camPos;
    if (!mPrimary.placed) {
        mPrimary.placed = 1;
        mPrimary.current = camPos;
    }
}

// 0x21253b (2342 B): places listener by ray-casting from the viewer towards the camera controller's focus point.
void cTSAudioListener::UpdateWorldWithCamera(cITSCameraSmoothSims1Controller *camera)
{
    if (!StateService()) return;
    if (!StateService()->GetSceneManager()) return;
    auto *const sceneMgr = static_cast<nTSSG::cISceneManager *>(StateService()->GetSceneManager());
    nGZSceneGraph::cIViewerRefNode *const view = sceneMgr->GetViewer();
    if (!view) return;
    auto *const sceneMgr2 = static_cast<nTSSG::cISceneManager *>(StateService()->GetSceneManager());
    nGZSceneGraph::cISceneNode *const scene = sceneMgr2->GetScene();
    if (!scene) return;

    nGZSceneGraph::cRigidTransform viewBuf;
    const nGZSceneGraph::cRigidTransform *const viewXf = view->GetView(&viewBuf, 0);

    nGZCompGeom::FrameMath frame{};
    frame.mFlags = 1;
    frame.mOffset[0] = viewXf->mValues[0];
    frame.mOffset[1] = viewXf->mValues[1];
    frame.mOffset[2] = viewXf->mValues[2];
    frame.SetRotation(viewXf->Rotation());

    const nGZCompGeom::Vec3 baseFwd{ts2_rva_ff394c[0], ts2_rva_ff394c[1], ts2_rva_ff394c[2]};
    const nGZCompGeom::Vec3 baseUp{ts2_rva_ff3958[0], ts2_rva_ff3958[1], ts2_rva_ff3958[2]};
    nGZCompGeom::Vec3 transformedFwd;
    frame.VectorTo(&transformedFwd, &baseFwd);
    const Vector3 forward = Normalize(transformedFwd);
    nGZCompGeom::Vec3 transformedUp;
    frame.VectorTo(&transformedUp, &baseUp);
    const Vector3 up = Normalize(transformedUp);
    const Vector3 camPos{frame.mOffset[0], frame.mOffset[1], frame.mOffset[2]};

    const nGZCompGeom::Vec3 focusVec = camera->GetCurrentPoint();
    const Vector3 focusPos{focusVec.x, focusVec.y, focusVec.z};

    auto *const viewNode = static_cast<nGZSceneGraph::cITransformNode *>(view);
    if (!mDirty) {
        const nGZSceneGraph::cRigidTransform currentXf = viewNode->GetLocalTransform();
        if (TransformMatchesLast(*this, currentXf)) return;
    }

    const nGZSceneGraph::cRigidTransform stored = viewNode->GetLocalTransform();
    mLastPos = {stored.mValues[0], stored.mValues[1], stored.mValues[2]};
    std::memcpy(mLastRot, stored.Rotation(), sizeof(mLastRot));
    mDirty = 0;

    const nGZCompGeom::Vec3 rayOrigin{camPos.x + 0.0f, camPos.y + 0.0f, camPos.z + 0.0f};
    const nGZCompGeom::Vec3 rayDir{forward.x, forward.y, forward.z};
    nGZCompGeom::cRay3 ray(rayOrigin, rayDir);

    auto *const strategyMgr = As<nTSSG::cQueryStrategyManager>(StateService()->GetQueryStrategyManager());
    nGZSceneGraph::cINearerIntersectionQueryStrategy *const strategy = strategyMgr->GetGroundOrHiddenFloorObject();

    const float tNum = (forward.x == 0.0f) ? (focusPos.y - camPos.y) : (focusPos.x - camPos.x);
    const float tDen = (forward.x == 0.0f) ? forward.y : forward.x;
    const float projectedZ = (tNum / tDen) * forward.z + camPos.z;
    const float dx = camPos.x - focusPos.x;
    const float dy = camPos.y - focusPos.y;
    const float dz = camPos.z - projectedZ;
    float dist = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx + dz * dz)));

    Vector3 targetPos{focusPos.x, focusPos.y, projectedZ};
    if (scene->SceneRayCast(&dist, strategy, &ray) != 0) {
        const nGZCompGeom::Vec3 hit = ray.PointAt(dist);
        targetPos = {hit.x, hit.y, hit.z};
    }

    float minHeight = 0.0f;
    float maxHeight = 0.0f;
    camera->GetZoomRange(&minHeight, &maxHeight);
    const float oneMinusZoom = 1.0f - camera->GetZoomFraction();

    targetPos.x -= mCameraOffset * forward.x;
    targetPos.y -= mCameraOffset * forward.y;
    targetPos.z = ((maxHeight - minHeight) * oneMinusZoom * mHeightScale + mMinHeight + targetPos.z) -
                  mCameraOffset * forward.z;

    int32_t room = 0;
    uint32_t level = 0;
    QueryRoomAndLevel(targetPos, room, level);

    Log(kCheatName, 5u, 0x2f0, kRoomLevelFmt, room, level);
    Log(kCheatName, 5u, 0x2f1, kListenerPosFmt, static_cast<double>(targetPos.x), static_cast<double>(targetPos.y),
        static_cast<double>(targetPos.z));

    Locked held(mLock);
    mRoom = room;
    mLevel = level;
    mCameraPos = camPos;
    mForward = forward;
    mUp = up;
    mFocusPos = focusPos;
    mPrimary.target = targetPos;
    if (!mPrimary.placed) {
        mPrimary.placed = 1;
        mPrimary.current = targetPos;
    }
}
