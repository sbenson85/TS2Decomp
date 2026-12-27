// cTSSimSystem (lane IV): the whole class in the standalone shape (src/ts/cTSSimSystem.h).
#include "rz/RZMessageServer.h"
#include "sg/cTSSGSystemHelpers.h"
#include "ts/cTSSimSystem.h"

#include "gz/cGZAny.h" // GZString, gz::AnyBoolean
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cIGZPersistResourceKeyFilter.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h" // ServiceQueryHolder
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cGZAllocatorService.h" // FreeThroughAllocatorService
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"
#include "simantics/TreeSimGlobals.h"
#include "simantics/cTSBehavior.h"
#include "ts/SimCheats.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSNeighborhoodConstants.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistSystem.h" // CachedFrameworkService
#include "ts/cTSSimulator.h"

#include <cstring>
#include <new>
#include <string>

namespace {

void *ResourceManager() { return GetCachedPersistResourceManager(); }
void *MessageServer() { return GetCachedMessageServer(); }
void AddCheatIfEnabled(cCheatCommand *cheat) { nTSSG::RegisterCheatIfTestingEnabled(cheat); }

void *PersistSystem() { return CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); }

// The COM framework's slot 3 GetClassObject(class, iid, out) into a counted member (released and nulled first).
void GetClassObject(uint32_t classId, uint32_t iid, SimSystemRef &out)
{
    cIGZCOM *const framework = GZCOM();
    framework->GetClassObject(classId, iid, out.AsPPVoid());
}

// The framework service cached at 0x10f5194 (filled from RZFramework the first time).
void *CachedFramework()
{
    void *&framework = CachedFrameworkService();
    if (!framework) framework = RZFramework();
    return framework;
}

// The cheat registry (framework slot 5 GetSystemService), slot 4 AddCommand adds a command.
void AddCheat(nGZCommandParser::cICommand *cheat)
{
    ScopedRef registry{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cITSCheatSystem::kClsid, cITSCheatSystem::kIid, &registry.mObject);
    if (registry.mObject) static_cast<cITSCheatSystem *>(registry.mObject)->AddCommand(cheat);
    registry.ReleaseObject();
}

// The settings registry (cIGZPropertyManagerString, class 0x0ac1887e, iid 0x6bb22f38).
constexpr uint32_t kFreeWillSetting = 0xebd68ff9;
constexpr uint32_t kInterruptSetting = 0xabd68fed;
constexpr uint32_t kModeNeighborhood = 0xabea28c7;
constexpr uint32_t kSkillStringTable = 0x89;
constexpr uint32_t kSkillStringIndex5B = 0x5b;
constexpr uint32_t kSkillStringIndex5C = 0x5c;
constexpr uint32_t kTraitStringTable = 0xad;
constexpr uint32_t kAspirationStringTable = 0xae;
constexpr uint32_t kMsgClearPendingLoads = 0xb2u;
constexpr uint32_t kMsgPreLotRemoval = 0xafu;
constexpr uint32_t kMsgFamilyDeleted = 0xa4u;
constexpr uint32_t kMsgFamilyEvicted = 0xa6u;
constexpr uint32_t kMsgNeighborhoodRemoved = 0xc6u;

cIGZPropertyManagerString *GetSettings(ScopedRef &settings)
{
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cGZPropertyManagerString::kServiceId, cIGZPropertyManagerString::kIid, &settings.mObject);
    return static_cast<cIGZPropertyManagerString *>(settings.mObject);
}

// The simulator (TSGlobals()->GetSimulator()) receives option changes via SetGlobal(id, value) (slot 16).
void NotifyOption(uint32_t id, uint8_t value)
{
    if (auto *const simulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator()))
        simulator->SetGlobal(static_cast<int16_t>(id), static_cast<int16_t>(value));
}

// PlaceOnLot's placement request (cTSObject::PlanRoute slot 186; 0x24 bytes on the original's stack). The bytes marked
// unset are not written by the original (stack leftovers there); ours zeroes them.
#pragma pack(push, 1)
struct PlaceRequest {
    uint8_t flag;            // +0x00 1
    uint8_t reserved1[3];
    int32_t x;               // +0x04 the lot centre's x << 16
    int32_t y;               // +0x08 y << 16
    int32_t level;           // +0x0c level + 1
    // The rest of TSObjectRouteRequest (ts/cTSObject.h).
    int32_t direction;        // +0x10 -1: search in a spiral
    uint8_t exact;            // +0x14 1, then 0 for the second try
    uint32_t avoidOccupied; // +0x15 1 (unaligned; the three flags after the first byte are 0)
    uint8_t useMargin;  // +0x19 0
    uint16_t approachRotation; // +0x1a 0xffff
    uint32_t destination; // +0x1c 0
    uint8_t allowedDirections; // +0x20 0xff: all
    uint8_t reserved21[3];
};
#pragma pack(pop)
static_assert(sizeof(PlaceRequest) == 0x24, "PlaceOnLot's request");

constexpr float kMinusOne = -1.0f;

} // namespace

// ---- helper functions (0x20ddda, 0x20e087, 0x4df0a0) ----

cIGZUnknown *__cdecl GetDebuggerService()
{
    return treesim::DebugService();
}

void *__cdecl GetCachedWinMgr()
{
    if (!ts2_rva_10cc2e4) {
        ServiceQueryHolder holder{nullptr};
        holder.QueryWithIdsA();
        ts2_rva_10cc2e4 = holder.mObject;
        holder.ReleaseObject();
    }
    return ts2_rva_10cc2e4;
}

cTSConstantsClient *__fastcall cTSSimSystemAdapters::ConstructConstantsClient(cTSConstantsClient *memory, void *, uint32_t tableId)
{
    ::new (memory) cTSConstantsClient;
    memory->mTableId = static_cast<uint16_t>(tableId);
    return memory;
}

// ---- construction ----

// 0x416810 (888 B): the service base (id 0xdae3783f, priority -0xf4240), the message id set, the counted pointers null,
// the flag bytes, the tuning floats, the two tables, both strings, the generator seeded from the clock, the cache, both
// key lists, then the five message ids. +0x38, +0x3c, +0x40, +0x46, +0xae, +0xf5, +0x114..+0x11f, +0x165 and +0x16c are
// not written.
cTSSimSystem::cTSSimSystem() : rz::cRZSystemService(kServiceId, kPriority)
{
    mMoveObjectsCheat = 0;
    mUnidentified42 = 0;
    mUnidentified43 = 0;
    mUnidentified44 = 0;
    mAllMenusCheat = 0;
    static constexpr float kTuning[6] = {0.002f, 0.02f, 0.1f, 0.002f, 0.02f, 0.1f};
    for (int i = 0; i < 6; ++i) mTuning[i] = kTuning[i];
    mFreeWill = 1;
    mAgingAllowed = 1;
    mPetAgingDisabled = 0;
    mInterrupt = 0;
    mUnidentifiedFlagAC = 1;
    mEnabled = 0;
    mDisableDepth = 0;
    mBugJarDecay = 1;
    mUnidentifiedF8 = 0x19;
    mPerfectFamilyFriendCount = 0.0f;
    mDirtyObjectUpkeepPenalty = 0;
    mBrokenObjectUpkeepPenalty = 0;
    mRandom.Construct(0xffffffff);
    mLoadingCount = 0;
    mTreeErrorDialogOpen = 0;
    static constexpr int32_t kTableA[9] = {0, 1, 1, 1, 0, -1, -1, -1, 0};
    static constexpr int32_t kTableB[9] = {-1, -1, 0, 1, 1, 1, 0, -1, 0};
    for (int i = 0; i < 9; ++i) {
        mTableA[i] = kTableA[i];
        mTableB[i] = kTableB[i];
    }
    for (uint32_t id : {kMsgClearPendingLoads, kMsgPreLotRemoval, kMsgFamilyDeleted, kMsgFamilyEvicted, kMsgNeighborhoodRemoved})
        mMessageIds.insert(id);
}

// 0x416ce0: the controller detached (slot 5) and dropped; the members then go in reverse order (the script parser, both
// key lists, the cache, the four service pointers, both strings, the behaviour and the object source, the id set).
cTSSimSystem::~cTSSimSystem() noexcept
{
    if (mController) {
        static_cast<cITSSimController *>(mController.Get())->Detach();
        mController.Assign(nullptr);
    }
}

cTSSimSystem *__fastcall cTSSimSystemAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSSimSystem;
}

// ---- cIGZUnknown ----

// 0x41a610: cITSSimSystem -> +0x1c, cIGZMessageTarget2 -> +0x20 (counted through the primary face's AddRef), else the
// service's QueryInterface.
bool cTSSimSystem::QueryInterface(uint32_t riid, void **out)
{
    void *face;
    if (riid == kMessageTargetIid) face = static_cast<cIGZMessageTarget2 *>(this);
    else if (riid == kIid) face = static_cast<cITSSimSystem *>(this);
    else return rz::cRZSystemService::QueryInterface(riid, out);
    *out = face;
    AddRef();
    return true;
}

uint32_t cTSSimSystem::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSSimSystem::Release() { return rz::cRZSystemService::Release(); }

// ---- cIGZSystemService ----

// 0x419100 (2512 B).
bool cTSSimSystem::Init()
{
    if (!rz::cRZSystemService::Init()) return false; // the base's (shared 0x144910): true
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    GetClassObject(0x1b5a2044, 0xfb5a203a, mTreeTableEntry);
    GetClassObject(0x1b269450, 0x7b269499, mBehavior);

    AddCheatIfEnabled(new cMoneyCheat);
    AddCheat(new cFixedMoneyCheat(1000, ts2_rva_dc3b0c));  // "kaChing"
    AddCheat(new cFixedMoneyCheat(50000, ts2_rva_dc3b14)); // "motherLode"
    AddCheat(new cFamilyFundsCheat);
    AddCheat(new cSetHourCheat);
    AddCheat(new cModifyNeighborhoodTerrainCheat);
    AddCheatIfEnabled(new cAllMenusCheat);
    AddCheatIfEnabled(new cDebugSocialCheat);
    AddCheatIfEnabled(new cDumpHappyCheat);
    AddCheatIfEnabled(new cDumpLotStateCheat);
    AddCheatIfEnabled(new cSimCheckTreeLoggingFullCheat);
    AddCheat(new cMaxMotivesCheat);
    AddCheat(new cMotiveDecayCheat);
    AddCheat(new cLockAspirationCheat);
    AddCheat(new cPlumbBobToggle);
    AddCheat(new cForceTwins);
    AddCheat(new cAddNeighborToFamily);
    AddCheatIfEnabled(new cDumpObjectInstancesCheat);

    ScopedRef settings{nullptr};
    cIGZPropertyManagerString *const registry = GetSettings(settings);
    {
        GZString name("freeWill");
        gz::AnyBoolean value(1);
        registry->AddNotification(target, kFreeWillSetting, &name, static_cast<cIGZAny *>(&value));
    }
    {
        GZString name("interrupt");
        gz::AnyBoolean value(0);
        registry->AddNotification(target, kInterruptSetting, &name, static_cast<cIGZAny *>(&value));
    }

    // The constants clients: cTSAutonomyConstantsClient and cTSNeighborhoodConstants.
    mAutonomyConstants = ::new cTSAutonomyConstantsClient();
    auto *const neighborhood = ::new cTSNeighborhoodConstants;
    neighborhood->mTableId = 4;
    neighborhood->mLoaded = 0;
    neighborhood->mValues[0] = 0;
    neighborhood->mValues[1] = 0;
    neighborhood->mValues[2] = 0;
    neighborhood->mFloats[1] = 1.0f;
    neighborhood->mFloats[2] = 1.0f;
    mNeighborhoodConstants = neighborhood;

    GetClassObject(0x9b7ef292, 0x9b7ef291, mObjectSource);
    GetClassObject(0x5b561442, 0x3b56143a, mAnimTable);
    mResources.Assign(static_cast<cIGZUnknown *>(ResourceManager()));
    mDebugger.Assign(GetDebuggerService());
    GetRandom()->Seed(0xffffffff);
    auto *const framework = static_cast<cIGZFrameWork *>(CachedFramework());
    framework->AddToTick(this);
    framework->AddToOnIdle(this);
    GetClassObject(cITSSimulatorScriptParser::kClassId, cITSSimulatorScriptParser::kIid, mScriptParser);
    static_cast<cITSSimulatorScriptParser *>(mScriptParser.Get())->Init();
    settings.ReleaseObject();
    return true;
}

// 0x41a950 (659 B).
bool cTSSimSystem::Shutdown()
{
    cIGZMessageTarget2 *const target = this;
    mMessageIds.RemoveNotifications(target, nullptr);
    mResourceCache.clear();
    mPendingLoads.clear();
    ScopedRef settings{nullptr};
    cIGZPropertyManagerString *const registry = GetSettings(settings);
    {
        GZString name("freeWill");
        registry->RemoveNotification(target, kFreeWillSetting, &name);
    }
    {
        GZString name("interrupt");
        registry->RemoveNotification(target, kInterruptSetting, &name);
    }
    mBehavior.Assign(nullptr);
    SetController(nullptr);
    mTreeTableEntry.Assign(nullptr);
    // The constants clients are deleted (slot 4, virtual deleting destructor) but the pointers kept.
    if (mAutonomyConstants) delete mAutonomyConstants;
    if (mNeighborhoodConstants) delete mNeighborhoodConstants;
    mAnimTable.Assign(nullptr);
    mResources.Assign(nullptr);
    mDebugger.Assign(nullptr);
    if (mScriptParser) {
        static_cast<cITSSimulatorScriptParser *>(mScriptParser.Get())->Shutdown();
        mScriptParser.Assign(nullptr);
    }
    auto *const framework = static_cast<cIGZFrameWork *>(CachedFramework());
    framework->RemoveFromTick(this);
    framework->RemoveFromOnIdle(this);
    const bool result = rz::cRZSystemService::Shutdown(); // the base's (shared 0x144910): true
    settings.ReleaseObject();
    return result;
}

// 0x419fb0 (612 B): the pending keys go to the persist system's loader (slot 6) while fewer than 1000 are there; then,
// for at most 10 ms, the first loading key: loaded (slot 8) -> taken into the cache (slot 72); else, unless the loader is
// on it (slot 9), every key is requeued until one the loader is on. Last the script parser's tick (slot 5).
bool cTSSimSystem::OnTick(uint32_t counter)
{
    void *const persist = PersistSystem();
    cRZStopwatch watch;
    watch.Construct(4);
    watch.Start();
    while (!mPendingLoads.empty() && mLoadingCount < 1000) {
        cGZPersistResourceKey key = mPendingLoads.front();
        mLoading.splice(mLoading.end(), mPendingLoads, mPendingLoads.begin());
        ++mLoadingCount;
        // cITSPersistSystem::QueueResourceLoad's generated signature still uses const ::Key16 * (db/methods of cTSPersistSystem).
        As<ifaces::cITSPersistSystem>(persist)->QueueResourceLoad(reinterpret_cast<const Key16 *>(&key), 0u, 60000u, 1u, 0u);
    }
    while (!mLoading.empty() && watch.Elapsed() < 10) {
        cGZPersistResourceKey key = mLoading.front();
        if (As<ifaces::cITSPersistSystem>(persist)->IsResourceAvailable(&key)) {
            mLoading.pop_front();
            --mLoadingCount;
            SimSystemRef resource;
            GetCachedResource(&key, 1, resource.AsPPVoid());
        } else {
            if (As<ifaces::cITSPersistSystem>(persist)->IsResourcePending(&key)) break;
            auto it = mLoading.begin();
            for (;;) {
                // cITSPersistSystem::QueueResourceLoad's generated signature still uses const ::Key16 * (db/methods of cTSPersistSystem).
        As<ifaces::cITSPersistSystem>(persist)->QueueResourceLoad(reinterpret_cast<const Key16 *>(&key), 0u, 60000u, 1u, 0u);
                if (++it == mLoading.end()) break;
                key = *it;
                if (As<ifaces::cITSPersistSystem>(persist)->IsResourcePending(&key)) break;
            }
        }
    }
    if (mScriptParser) static_cast<cITSSimulatorScriptParser *>(mScriptParser.Get())->OnTick(counter);
    return true;
}

// 0x419f90: the script parser's idle (slot 6).
bool cTSSimSystem::OnIdle(uint32_t counter)
{
    if (mScriptParser) static_cast<cITSSimulatorScriptParser *>(mScriptParser.Get())->OnIdle(counter);
    return true;
}

// ---- cIGZMessageTarget2 ----

// 0x417280 (669 B). The message as cIGZMessage2Standard (0x65297976): 0xb2 clears the pending keys; the two settings'
// messages carry an any (slot 15) whose byte becomes interrupt (slot 15) / free will (slot 9). Family deleted (0xa4),
// family evicted (0xa6), pre-lot removal (0xaf) and neighbourhood removed (0xc6) go to the scripts (the app's slot 26, its
// slot 54 BroadcastTreeEvent) when the game state controller's GetModeId() answers 0xabea28c7 (neighbourhood). The message's
// slots 9 and 14 are its getters (no arguments: the original pushes three / two zeros to them, which they do not take).
// ORIGINAL-BUG: those 12 bytes stay on the original's stack, so its epilogue pops them into edi / ebx / esi (zeros, or
// slot 14's value) and returns them to its caller; ours keeps the caller's registers, as the calling convention requires.
bool cTSSimSystem::DoMessage(void *message)
{
    if (!message) return false;
    SimSystemRef standard;
    bool handled = false;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) {
        auto *const msg = static_cast<cIGZMessage2Standard *>(standard.Get());
        const uint32_t type = msg->GetType();
        if (type == kMsgClearPendingLoads) {
            mPendingLoads.clear();
            handled = true;
        } else if (type == kInterruptSetting && msg->HasData2()) {
            SetInterrupt(static_cast<const uint8_t *>(msg->GetVoid2())[4]);
            handled = true;
        } else if (type == kFreeWillSetting && msg->HasData2()) {
            SetFreeWill(static_cast<const uint8_t *>(msg->GetVoid2())[4]);
            handled = true;
        } else {
            auto *const gameState = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
            ifaces::GscObjectTable *const scripts = TSGlobals()->GetObjectTable();
            if (scripts && gameState && gameState->GetModeId() == kModeNeighborhood) {
                const char *eventName = nullptr;
                bool passData2 = false;
                // Re-read GetType() to preserve the original's exact virtual call sequence (logged by SimSystem_Run).
                switch (msg->GetType()) {
                case kMsgPreLotRemoval:
                    if (msg->HasData1()) eventName = "NS_PreLotRemoval";
                    break;
                case kMsgFamilyDeleted:
                    if (msg->HasData1()) eventName = "NS_FamilyDeleted";
                    break;
                case kMsgFamilyEvicted:
                    if (msg->HasData1() && msg->HasData2()) {
                        eventName = "NS_FamilyEvictedFromLot";
                        passData2 = true;
                    }
                    break;
                case kMsgNeighborhoodRemoved:
                    if (msg->HasData1() && msg->HasData2()) eventName = "NS_NeighborhoodRemoved";
                    break;
                default:
                    break;
                }
                if (eventName) {
                    cRZString name(eventName);
                    // Only the eviction passes the message's data 2, read before data 1.
                    const uint32_t value2 = passData2 ? msg->GetData2() : 0;
                    const uint32_t value = msg->GetData1();
                    scripts->BroadcastTreeEvent(&name, value, value2, 0u, 0u);
                    handled = true;
                }
            }
        }
    }
    return handled;
}

// ---- cITSSimSystem ----

// 0x418ab0: ids 1000-1005; *out is zeroed first, also for other ids.
bool cTSSimSystem::GetTuning(uint32_t id, float *out)
{
    *out = 0.0f;
    if (id - 1000 > 5) return false;
    *out = mTuning[id - 1000];
    return true;
}

// 0x41a710.
bool cTSSimSystem::SetTuning(uint32_t id, float value)
{
    if (id - 1000 > 5) return false;
    mTuning[id - 1000] = value;
    return true;
}

// 0x41a8f0: nothing for the same controller; the old one detached (slot 5) and dropped, the new one counted and attached
// (slot 4).
void cTSSimSystem::SetController(cIGZUnknown *controller)
{
    if (mController.Get() == controller) return;
    if (mController) {
        static_cast<cITSSimController *>(mController.Get())->Detach();
        mController.Assign(nullptr);
    }
    if (controller) {
        mController.Assign(controller);
        static_cast<cITSSimController *>(mController.Get())->Attach();
    }
}

// 0x41a7e0, 0x41a680, 0x41a7b0, 0x41a6b0: the byte, then the simulator global.
void cTSSimSystem::SetFreeWill(uint8_t on)
{
    mFreeWill = on;
    NotifyOption(0x1e, on);
}
void cTSSimSystem::SetFlagA9(uint8_t on)
{
    mAgingAllowed = on;
    NotifyOption(0x2a, on);
}
void cTSSimSystem::SetFlagAA(uint8_t on)
{
    mPetAgingDisabled = on;
    NotifyOption(0x38, on);
}
void cTSSimSystem::SetFlagF4(uint8_t on)
{
    mBugJarDecay = on;
    NotifyOption(0x39, on);
}

// 0x41b360.
void cTSSimSystem::PopB0()
{
    if (mDisableDepth) --mDisableDepth;
}

// 0x418bf0: out's slot 17 (Copy) from the string; true.
bool cTSSimSystem::CopyStringB4(cIGZString *out)
{
    out->Copy(*As<cIGZString>(&mUnidentifiedB4));
    return true;
}

// 0x41a890 / 0x41a850: the string's slot 16 (operator=), its result returned.
void *cTSSimSystem::SetStringB4(const cIGZString *text) { return &As<cIGZString>(&mUnidentifiedB4)->operator=(*text); }
void *cTSSimSystem::SetStringD4(const cIGZString *text) { return &As<cIGZString>(&mTreeLocation)->operator=(*text); }

// 0x41a860.
void cTSSimSystem::SetStringD4Text(const char *text)
{
    if (text) mTreeLocation.mString.assign(text, std::strlen(text));
}

// 0x41a260: the kind's string index (0 -> 1) in table 0x89; false for the two kinds that have none.
bool cTSSimSystem::GetSkillName(uint32_t skill, cIGZString **out)
{
    int32_t index = SkillStringIndex(skill);
    if (index == -1) return false;
    if (index == 0) index = 1;
    return LoadTableString(kSkillStringTable, uint32_t(index), out);
}
bool cTSSimSystem::GetString89_5B(cIGZString **out) { return LoadTableString(kSkillStringTable, kSkillStringIndex5B, out); } // 0x41a240
bool cTSSimSystem::GetString89_5C(cIGZString **out) { return LoadTableString(kSkillStringTable, kSkillStringIndex5C, out); } // 0x41a220

// 0x41a390: table 0xad by flag; false for other flags.
bool cTSSimSystem::GetStringAD_A(uint32_t flag, cIGZString **out)
{
    uint32_t index;
    switch (flag) {
    case 0x800: index = 6; break;
    case 1: index = 2; break;
    case 2: index = 1; break;
    case 4: index = 5; break;
    case 0x2000: index = 7; break;
    case 0x4000: index = 4; break;
    default: return false;
    }
    return LoadTableString(kTraitStringTable, index, out);
}

// 0x41ac80: table 0xae by value; false for other values.
bool cTSSimSystem::GetStringAE_A(uint32_t value, cIGZString **out)
{
    uint32_t index;
    switch (value) {
    case 2: index = 1; break;
    case 3: index = 2; break;
    case 4: index = 3; break;
    case 7: index = 4; break;
    case 8: index = 5; break;
    case 9: index = 6; break;
    case 10: index = 7; break;
    case 12: index = 0xf; break;
    default: return false;
    }
    return LoadTableString(kAspirationStringTable, index, out);
}

// 0x41a2a0: table 0xad by flag; other flags are the index themselves.
bool cTSSimSystem::GetStringAD_B(uint32_t flag, cIGZString **out)
{
    uint32_t index;
    switch (flag) {
    case 0x800: index = 0xd; break;
    case 1: index = 9; break;
    case 2: index = 8; break;
    case 4: index = 0xc; break;
    case 0x2000: index = 0xe; break;
    case 0x4000: index = 0xb; break;
    default: index = flag; break;
    }
    return LoadTableString(kTraitStringTable, index, out);
}

// 0x41abf0: table 0xae by value; false for other values.
bool cTSSimSystem::GetStringAE_B(uint32_t value, cIGZString **out)
{
    uint32_t index;
    switch (value) {
    case 2: index = 8; break;
    case 3: index = 9; break;
    case 4: index = 10; break;
    case 7: index = 0xb; break;
    case 8: index = 0xc; break;
    case 9: index = 0xd; break;
    case 10: index = 0xe; break;
    case 12: index = 0x10; break;
    default: return false;
    }
    return LoadTableString(kAspirationStringTable, index, out);
}

// 0x4170c0, 0x4170e0, 0x417100, 0x417110, 0x4170d0, 0x4170f0: the behaviour's slots (no null check).
uint32_t cTSSimSystem::GetBaseIdForKind(uint32_t kind) { return As<ifaces::cTSBehavior>(mBehavior.Get())->GetBaseIdForKind(kind); }
uint32_t cTSSimSystem::GetMaxIdForKind(uint32_t kind) { return As<ifaces::cTSBehavior>(mBehavior.Get())->GetMaxIdForKind(kind); }
void cTSSimSystem::LoadBreakpoints(void *file) { As<ifaces::cTSBehavior>(mBehavior.Get())->LoadBreakpoints(file); }
void cTSSimSystem::BehaviorNothing() { static_cast<cITSBehavior *>(mBehavior.Get())->Nothing42(); }
void cTSSimSystem::GetKindName(uint32_t kind, cIGZString *out) { As<ifaces::cTSBehavior>(mBehavior.Get())->GetKindName(kind, out); }
uint32_t cTSSimSystem::GetKindForId(uint32_t treeId) { return As<ifaces::cTSBehavior>(mBehavior.Get())->GetKindForId(treeId); }

// 0x419bf0 (660 B): the definition's object (the app's slot 26: slot 16 CreateObject, slot 29 FindObject) is placed at
// the lot centre (cITSMainToolbar slot 76 for the main window's half sizes, cIGZWin slots 50 / 49), exactly first
// (PlanRoute slot 186), then anywhere near; placed: moved there (SetPosition slot 171) and, for a kind-0x13 object,
// announced (0xaf6129b0). Not placeable: the object is deleted again (DeleteObject slot 17). Definitions of kind 7
// (GetDefinition()->GetField(9)) are skipped.
void cTSSimSystem::PlaceOnLot(cIGZUnknown *definition)
{
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    const uint16_t id = static_cast<uint16_t>(objects->CreateObject(definition, 0u, 0u, 0u));
    void *const object = objects->FindObject(int32_t(int16_t(id)));
    if (!object) return;
    if (As<ifaces::cITSObjectSelector>(definition)->GetDefinition()->GetField(9u) == 7) return; // original does not delete the created object here
    auto *const pointQuery = static_cast<cITSWorldPointQuery *>(GetCachedSingletonB());
    auto *const winMgr = static_cast<cIGZWinMgr *>(GetCachedWinMgr());
    auto *const mainWindow = As<ifaces::cIGZWin>(winMgr->GetMainWindow());
    struct {
        float x, y;
        int32_t level;
    } centre = {kMinusOne, kMinusOne, 0};
    const int32_t halfHeight = mainWindow->GetHeight() > 0 ? mainWindow->GetHeight() / 2 - 1 : 0;
    const int32_t halfWidth = mainWindow->GetWidth() > 0 ? mainWindow->GetWidth() / 2 - 1 : 0;
    if (pointQuery->QueryWorldPoint(halfWidth, halfHeight, &centre)) {
        PlaceRequest request{};
        request.flag = 1;
        request.x = int32_t(centre.x) << 16;
        request.y = int32_t(centre.y) << 16;
        request.level = centre.level + 1;
        request.direction = -1;
        request.exact = 1;
        request.avoidOccupied = 1;
        request.useMargin = 0;
        request.approachRotation = 0xffff;
        request.destination = 0;
        request.allowedDirections = 0xff;
        float placed[3] = {kMinusOne, kMinusOne, 0.0f};
        auto *const tsObject = As<ifaces::cTSObject>(object);
        if (tsObject->PlanRoute(&request, placed, nullptr)) {
            tsObject->SetPosition(placed, 0u, 1u);
            if (tsObject->ObjectKind() != 0x13) return;
            // cRZMessage2Standard::operator new is noexcept, so guard the whole send on non-null.
            if (auto *const announce = new cRZMessage2Standard) {
                announce->AddRef();
                announce->SetType(0xaf6129b0u);
                announce->SetVoid1(object);
                As<ifaces::cIGZMessageServer>(MessageServer())->MessageSend(announce);
                announce->Release();
            }
            return;
        }
        request.exact = 0;
        if (tsObject->PlanRoute(&request, placed, nullptr)) {
            tsObject->SetPosition(placed, 0u, 1u);
            return;
        }
    }
    objects->DeleteObject(uint32_t(id));
}

// 0x418ea0 (526 B): the resource of `type` and `instance` in the container's group (its slot 17, the group's slot 11):
// the resource manager's when it has it (slot 11, then slot 3); else a 'TPRP' or 'NCRT' resource made by its class
// (cTSTreeProperties 0x1cb36828 / cTSTreeConstants 0x5452434e), keyed (SetKey slot 4), cached (slot 8) and asked for `iid`.
bool cTSSimSystem::GetObjectResource(cIGZUnknown *container, uint32_t type, uint32_t instance, uint32_t iid, void **out)
{
    cITSResourceGroup *const group = static_cast<cITSResourceContainer *>(container)->GetGroup(instance);
    if (!group) return false;
    cGZPersistResourceKey key;
    key.type = type;
    key.group = group->GetGroupId();
    key.instance = uint32_t(int32_t(int16_t(instance)));
    key.resource = 0;
    auto *const resources = As<ifaces::cIGZPersistResourceManager>(mResources.Get());
    if (resources->IsResourceCached(&key)) return resources->GetResource(&key, iid, out, 0, 0u) != 0;
    SimSystemRef resource;
    if (type == 0x54505250) { // 'TPRP'
        SimSystemRef maker;
        GetClassObject(0x1cb36828u, 0x1b36c827u, maker);
        auto *const props = static_cast<cITSTreePropertiesMaker *>(maker.Get());
        if (props->Initialize(container, instance)) {
            props->LoadFromService();
            resource.Assign(props->AsPersistResource());
        }
    } else if (type == 0x5452434e) { // 'NCRT'
        SimSystemRef maker;
        GetClassObject(0x5452434eu, 0x5c1286d6u, maker);
        auto *const constants = static_cast<cITSTreeConstantsMaker *>(maker.Get());
        if (constants->LoadFromGroup(group, instance) == 0) resource.Assign(constants->AsPersistResource());
    } else {
        return false;
    }
    if (!resource) return false;
    As<ifaces::cIGZPersistResource>(resource.Get())->SetKey(&key);
    resources->CacheResource(As<ifaces::cIGZPersistResource>(resource.Get()));
    return resource.Get()->QueryInterface(iid, out);
}

// 0x418c50 (589 B): the cached resource asked for `iid`; with the debugger running, or for a record the resource manager
// marks as plain (FindSegmentWithKey record answers cITSPersistDBSegment 0x3b2271bb with GetKind() == 1), the manager's
// GetResource instead. Otherwise the persist system loads it (GetResourceSpeculative) and it is cached.
bool cTSSimSystem::GetCachedResource(const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    auto *const resources = As<ifaces::cIGZPersistResourceManager>(mResources.Get());
    if (mDebugger) return resources->GetResource(key, iid, out, 0, 0u) != 0;
    const auto found = mResourceCache.find(*key);
    if (found != mResourceCache.end()) return found->second.Get()->QueryInterface(iid, out);
    bool cache = true;
    SimSystemRef record;
    bool result;
    if (resources->FindSegmentWithKey(key, record.AsPPVoid())) {
        SimSystemRef info;
        if (record.Get()->QueryInterface(cITSPersistDBSegment::kIid, info.AsPPVoid()))
            cache = static_cast<cITSPersistDBSegment *>(info.Get())->GetKind() != 1;
    }
    if (!cache) {
        result = resources->GetResource(key, iid, out, 0, 0u) != 0;
    } else {
        SimSystemRef resource;
        uint8_t loaded = 0;
        void *const persist = PersistSystem();
        // GetResourceSpeculative returns its bool in al (upper 24 bits of eax may be non-zero in the fake/original).
        if (!static_cast<uint8_t>(As<ifaces::cITSPersistSystem>(persist)->GetResourceSpeculative(key, 1u, resource.AsPPVoid(), &loaded))) return false;
        mResourceCache.insert(std::pair<cGZPersistResourceKey, SimSystemRef>(*key, resource));
        result = resource.Get()->QueryInterface(iid, out);
    }
    return result;
}

// 0x41a460 (426 B): every key of `type` the resource manager has (slot 18 with cGZPersistResourceKeyFilterByType)
// appended to the pending keys; the key block (the allocator service's) freed through the service.
void cTSSimSystem::QueueResourcesOfType(uint32_t type, uint32_t)
{
    struct {
        cGZPersistResourceKey *first = nullptr, *last = nullptr, *end = nullptr;
    } keys;
    auto *const filter = new cGZPersistResourceKeyFilterByType(type);
    if (filter) filter->AddRef();
    As<ifaces::cIGZPersistResourceManager>(mResources.Get())->GetResourceKeyList(&keys, As<ifaces::cIGZPersistResourceKeyFilter>(filter));
    for (const cGZPersistResourceKey *key = keys.first; key != keys.last; ++key) mPendingLoads.push_back(*key);
    if (filter) filter->Release();
    if (keys.first) FreeThroughAllocatorService(keys.first, 1);
}

// 0x417120.
uint32_t cTSSimSystem::AgeGroup(int32_t age)
{
    if (age <= 1) return 0xd;
    if (age <= 2) return 2;
    if (age <= 0xf) return 1;
    if (age <= 0x12) return 3;
    return age <= 0x32 ? 0 : 4;
}

// 0x418b50: SimDoNodeActionLog static storage at 0x1014a18 (src/app/StaticInitHT.h).
void *cTSSimSystem::GetStaticTable() { return &ts2_rva_1014a18; }

// ---- the string helpers ----

// 0x41b1d0 (386 B). The original allocates and immediately releases an unused empty cRZString before calling
// GetResource; omitted here because no caller can observe it.
bool cTSSimSystem::LoadTableString(uint32_t table, uint32_t index, cIGZString **out)
{
    cGZPersistResourceKey key;
    key.type = 0x2026960b;
    key.group = 0x7fa7dc7c;
    key.instance = (table << 16) | index;
    key.resource = 0;
    void *resource = nullptr;
    void *const resources = ResourceManager();
    bool result = false;
    if (As<ifaces::cIGZPersistResourceManager>(resources)->GetResource(&key, cRZString::kGZIID_cIGZString, &resource, 0u, 0u)) {
        auto *text = static_cast<cRZString *>(::operator new(0x20));
        if (text) {
            const uint32_t length = As<cIGZString>(resource)->Strlen();
            const char *const chars = As<cIGZString>(resource)->Data();
            ::new (text) cRZString(chars, length);
        }
        cIGZString *const base = text;
        cIGZString *const old = *out;
        if (base != old) {
            if (base) base->AddRef();
            *out = base;
            if (old) old->Release();
        }
        result = true;
    }
    if (resource) As<cIGZString>(resource)->Release();
    return result;
}

// 0x41ad10 (636 B): a switch over the kinds 1-0xa7.
int32_t __cdecl cTSSimSystem::SkillStringIndex(uint32_t skill)
{
    switch (skill) {
    case 1: return 0x4a;
    case 2: case 0x40: case 0x45: case 0x51: case 0x5a: case 0x63: case 0x7f: case 0xa7: return 1;
    case 3: return 2;
    case 4: return 3;
    case 6: return 5;
    case 7: case 0x44: return 6;
    case 8: case 0x41: case 0x43: case 0x77: case 0x85: return 7;
    case 0xa: return 9;
    case 0xb: return 0xa;
    case 0xc: case 0x7b: case 0x80: case 0x84: return 0xb;
    case 0xe: return 0xd;
    case 0xf: return 0xe;
    case 0x10: return 0xf;
    case 0x11: return 0x10;
    case 0x12: case 0x49: case 0x53: return 0x11;
    case 0x13: case 0x21: case 0x48: case 0x52: return 0x20;
    case 0x14: case 0x55: return 0x13;
    case 0x15: case 0x54: return 0x14;
    case 0x16: return 0x15;
    case 0x17: return 0x16;
    case 0x18: return 0x17;
    case 0x19: case 0x25: case 0x32: case 0x33: case 0x34: case 0x35: case 0x37:
    case 0x8d: case 0x8e: case 0x8f: case 0x90: case 0x91: case 0x92: return 0x5b;
    case 0x1a: return 0x19;
    case 0x1b: return 0x1a;
    case 0x1c: case 0x6e: return 0x3f;
    case 0x1d: case 0x1e: case 0x47: case 0x57: case 0x5e: return 0x1d;
    case 0x1f: return 0x1e;
    case 0x22: return 0x21;
    case 0x23: return 0x22;
    case 0x24: return 0x23;
    case 0x26: return 0x25;
    case 0x27: case 0x39: case 0x3a: return 0x26;
    case 0x28: return 0x27;
    case 0x29: return 0x28;
    case 0x2a: return 0x29;
    case 0x2b: return 0x2a;
    case 0x2c: return 0x2b;
    case 0x2d: return 0x2c;
    case 0x2e: return 0x2d;
    case 0x2f: return 8;
    case 0x30: return 0x61;
    case 0x31: return 4;
    case 0x38: return 0x5d;
    case 0x3b: return 0x62;
    case 0x3c: return 0x6c;
    case 0x3d: return 0x6d;
    case 0x3e: return 0x6e;
    case 0x3f: return 0x6f;
    case 0x46: case 0x56: case 0x5f: case 0x60: return 0x1b;
    case 0x4a: case 0x83: return 0x4c;
    case 0x4b: return 0x4b;
    case 0x4c: return 0x2f;
    case 0x4d: return 0x30;
    case 0x4e: return 0x31;
    case 0x4f: return 0x32;
    case 0x50: return 0x5e;
    case 0x58: return 0x55;
    case 0x5b: return 0x33;
    case 0x5c: return 0x34;
    case 0x5d: return 0x35;
    case 0x62: return 0x36;
    case 0x64: case 0x6c: return 0x37;
    case 0x65: return 0x38;
    case 0x66: return 0x39;
    case 0x67: return 0x3a;
    case 0x69: return 0x3b;
    case 0x6a: return 0x3c;
    case 0x6b: return 0x3d;
    case 0x6d: return 0x3e;
    case 0x6f: return 0x40;
    case 0x70: return 0x41;
    case 0x71: return 0x42;
    case 0x72: return 0x43;
    case 0x73: return 0x44;
    case 0x74: case 0x75: return 0x45;
    case 0x76: return 0x46;
    case 0x78: return 0x47;
    case 0x79: return 0x48;
    case 0x7a: case 0x89: return 0x4f;
    case 0x7c: case 0x81: return -1;
    case 0x7d: return 0x49;
    case 0x82: return 0xc;
    case 0x86: return 0x4d;
    case 0x87: return 0x4e;
    case 0x88: return 0x5f;
    case 0x8a: return 0x56;
    case 0x8b: return 0x5a;
    case 0x8c: return 0x59;
    case 0x93: return 0x60;
    case 0x94: return 0x63;
    case 0x95: return 0x64;
    case 0x96: return 0x65;
    case 0x97: return 0x66;
    case 0x98: return 0x67;
    case 0x99: return 0x68;
    case 0x9a: return 0x69;
    case 0x9b: return 0x6a;
    case 0x9c: return 0x6b;
    case 0x9d: return 0x70;
    case 0x9e: return 0x71;
    case 0xa6: return 0x79;
    default: return 0;
    }
}
