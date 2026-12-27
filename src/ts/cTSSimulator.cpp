#include "ts/cTSSimulator.h"

#include "app/AppInit.h" // GetLanguageService, GetOptionMask, HasOptionBits
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZMessageTarget.h" // cGZMessage
#include "gz/cIGZOStream.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer (declared with the clipboard manager)
#include "gz/cICommand.h"
#include "ifaces/TokenLanguageService.h"
#include "ifaces/cGZFramework.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cIEdithObject.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "rz/RZAutoRef.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h" // GetCachedCommonSystem
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "sg/SgSystemService.h"
#include "sg/cIAnimTimer.h"
#include "sg/cICustomAnimTimer2.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTSSGSystemHelpers.h" // RegisterCheatIfTestingEnabled
#include "simantics/TokenExpander.h" // GetSecondLanguageService
#include "ts/cAgeSimsCheat.h"
#include "ts/cFBACheat.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSPersistContext.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSNeighborhoodConstants.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSWantSimulator.h"

#include <cmath>
#include <new>

// Defined in src/ts/TSNeighborhoodHelpers.cpp.
int32_t __cdecl ComputeBusinessLotValue(int32_t lotNumber);

// Message types the simulator sends or receives.
namespace {
constexpr uint32_t kMsgObjectRemoved = 0x82;      // data1: the object index that went away
constexpr uint32_t kMsgGameSpeedChanged = 0x86;
constexpr uint32_t kMsgNewMinute = 0x88;         // also on SetDateTime
constexpr uint32_t kMsgNewDay = 0x89;
constexpr uint32_t kMsgClockStateChanged = 0x8d;
constexpr uint32_t kMsgGlobal3 = 0x93;
constexpr uint32_t kMsgGlobal2 = 0x9b;
constexpr uint32_t kMsgSixtyTicks = 0xe2;       // instead of the clock messages while kClockMode bit 2 is set
constexpr uint32_t kMsgSetGameSpeed = 0x4b46aebf;
constexpr uint32_t kMsgSetPaused = 0xcbccdece;
constexpr uint32_t kMsgNewHour = 0xd08962d0;
constexpr uint32_t kMsgLotBusinessClosed = 0xf0597bf3;
constexpr uint32_t kMsgLotBusinessOpened = 0xf0597bec;
constexpr uint32_t kMsgFundsChanged = 0x5ab4fe71; // the old message server's

constexpr uint32_t kGZSerializableIid = 0xe4fda3d4;
constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kStreamVersion = 0xd8;
constexpr uint32_t kSettingsService = 0xac1887e;
constexpr uint32_t kPropertySetIid = 0x4bb0d269;

// Typed views for slots whose db/methods entries live in unmerged sibling lanes or differ in return type:
// - cITSGameStateController slot 10 (GetCurrentLotInfo, lane 261219f in Ghidra; returns cITSLotInfo*)
class cITSGameStateControllerLotView : public padslots::PadAfter<cIGZUnknown, 7> {
public:
    virtual ifaces::cITSLotInfo *GetCurrentLotInfo() = 0; // slot 10
};

constexpr uint32_t kOwnedLotValueFloatId = 3; // cTSNeighborhoodConstants::GetFloat id

// mTickFlags.
constexpr uint8_t kTickAnimate = 1;
constexpr uint8_t kTickSimulate = 2;
constexpr uint8_t kTickPaused = 4;

constexpr int32_t kMaxTicksPerFrame = 125;
constexpr int32_t kMaxTickBudget = 0x1482;      // milliseconds
constexpr uint32_t kMaxFrameMilliseconds = 250;

// Object-table flags (kTestFlag) and object attributes RunObjects reads.
constexpr uint32_t kObjectInError = 4;
constexpr uint32_t kObjectRuns = 1;
constexpr uint32_t kObjectRunsPaused = 2;
constexpr uint32_t kObjectSkipped = 0x10000; // cTSObject::TestFlags
constexpr uint32_t kAttributeSleepFlags = 0x38; // low three bits set: the object does not run
constexpr uint32_t kAttributeHourlyA = 0x4d;    // summed into kGlobal38 each new hour
constexpr uint32_t kAttributeHourlyB = 0x4c;    // summed into kGlobal39

constexpr int32_t kMillisecondsPerTick = 42;

// The business-info resource: its persist context, record type and interface.
constexpr uint32_t kLotPersistContext = 0xd0590041;
constexpr uint32_t kBusinessInfoType = 0x104f6a6e;
constexpr uint32_t kBusinessInfoIid = 0x104f6a72;

constexpr char kEdithConfigFlagsKey[] = "edithConfigFlags";

// Global kCommandLineFlags: the testing-cheat command-line switches.
enum CommandLineFlag : uint16_t {
    kDemo = 0x1,
    kNoVisitors = 0x2,
    kNoNpcs = 0x4,
    kEdithDebug = 0x8,
    kPersonalityDemo = 0x10,
    kNoStrays = 0x20,
};

// GetClockState's answers (the lighting's time of day).
enum ClockState : uint32_t {
    kDay = 0,
    kDusk = 1,
    kNight = 2,
    kDawn = 3,
};

// What cITSGameStateController::GetLotTransitionInfo fills in (0x14 bytes).
struct TransitionInfo {
    uint8_t mActive;
    uint8_t mVisiting;
    int32_t mUnidentified4;
    int32_t mFamilyLotId;
    int32_t mUnidentifiedC;
    uint8_t mFlag;
};
static_assert(sizeof(TransitionInfo) == 0x14);

// A cRZMessage2Standard of `type` with data1 `data`, sent at once through the cached message server.
void SendSimMessage(uint32_t type, uint32_t data)
{
    cRZMessage2Standard *message = new cRZMessage2Standard;
    message->AddRef();
    message->SetType(type);
    message->SetData1(data);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
    message->Release();
}

// A framework system service into `held` (left null when there is no framework or service).
void GetService(uint32_t clsid, uint32_t iid, RZAutoRef &held)
{
    cIGZFrameWork *framework = RZFramework();
    if (framework != nullptr) As<ifaces::cGZFramework>(framework)->GetSystemService(clsid, iid, &held.mObject);
}

cIGZPropertySetString *Settings(RZAutoRef &held) { return static_cast<cIGZPropertySetString *>(held.mObject); }

cITSSimSystem *SimService() { return static_cast<cITSSimSystem *>(GetCachedSingletonC()); }

nTSSG::cITSSGSystem *StateService()
{
    return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
}

cRZRandom *SimRandom(cITSSimSystem *service) { return service->GetRandom(); }

nTSSG::cICustomAnimTimer2 *AnimationTimer()
{
    return static_cast<nTSSG::cICustomAnimTimer2 *>(StateService()->GetAnimTimer());
}

nGZSceneDBAnim::cIAnimTimer *AsTimer(nTSSG::cICustomAnimTimer2 *timer) { return timer; }

cITSExpenseReport *NewExpenseReport()
{
    return cTSExpenseReport::Create();
}

// A counted assignment (cRZAutoRefCount::Assign's order): nothing for the same report.
void AssignReport(cITSExpenseReport *&slot, cITSExpenseReport *report)
{
    cITSExpenseReport *old = slot;
    if (report == old) return;
    if (report) report->AddRef();
    slot = report;
    if (old) old->Release();
}

void ReleaseAndClear(cITSExpenseReport *&report)
{
    if (report) report->Release();
    report = nullptr;
}

int32_t DayNumber(int32_t year, int32_t month, int32_t day)
{
    if (year < 1900 || static_cast<uint32_t>(month - 1) > 11) return 0;
    int32_t days = (year - 1900) * 360;
    return month > 1 ? days + day - 1 + month * 30 - 30 : days + day - 1;
}
} // namespace

// ---- the overlay callback ------------------------------------------------------------------------------------------

cTSSimulator::OverlayCallback::OverlayCallback()
{
    ImportSlot<void(__cdecl *)(void *, int32_t), &ts2_rva_d9a6fc>()(this, kGameOverlayActivated);
}

void cTSSimulator::OverlayCallback::Run(void *param, bool, uint64_t) { Run(param); }

void cTSSimulator::OverlayCallback::Run(void *param)
{
    auto *owner = reinterpret_cast<cTSSimulator *>(reinterpret_cast<char *>(this) - offsetof(cTSSimulator,
                                                                                               mOverlayCallback));
    cITSSimulator *simulator = owner;
    if (*static_cast<uint8_t *>(param) != 0)
        simulator->Pause(true);
    else
        simulator->SetGameSpeed(2, true);
}

cTSSimulator::OverlayCallback::~OverlayCallback()
{
    if (mFlags & 1) ImportSlot<void(__cdecl *)(void *), &ts2_rva_d9a710>()(this);
}

// ---- construction --------------------------------------------------------------------------------------------------

cTSSimulator::cTSSimulator()
{
    mFrameWatch.Construct(4);
    mTodaysReport = NewExpenseReport();
    if (mTodaysReport) mTodaysReport->AddRef();
    for (uint32_t id : {kMsgObjectRemoved, kMsgGlobal3, kMsgGlobal2, kMsgSetGameSpeed, kMsgSetPaused,
                        kMsgLotBusinessOpened, kMsgLotBusinessClosed})
        mMessageIds.insert(id);
    for (uint32_t &frame : mTicksPerFrame) frame = 1;
    for (int i = 0; i < kPastReports; ++i) {
        cITSExpenseReport *report = NewExpenseReport();
        if (report) report->AddRef(); // the vector's reference
        mPastReports.push_back(report);
    }
}

cTSSimulator::~cTSSimulator() noexcept
{
    if (mBusinessInfo) static_cast<cIGZUnknown *>(mBusinessInfo)->Release();
    if (mTodaysReport) mTodaysReport->Release();
    for (cITSExpenseReport *report : mPastReports)
        if (report) report->Release();
    if (mAttachment) mAttachment->Release();
}

cITSSimulator *cTSSimulator::Create()
{
    cTSSimulator *simulator = new (std::nothrow) cTSSimulator;
    return simulator ? simulator->Simulator() : nullptr;
}

// ---- cIGZUnknown ---------------------------------------------------------------------------------------------------

bool cTSSimulator::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kUnknownIid || riid == cITSSimulator::kIid || riid == kGZSerializableIid) {
        *out = Simulator();
        AddRef();
        return true;
    }
    return false;
}

uint32_t cTSSimulator::AddRef() { return ++mRefs; }

uint32_t cTSSimulator::Release()
{
    if (static_cast<uint32_t>(mRefs) <= 1) {
        delete this;
        return 0;
    }
    return --mRefs;
}

// ---- cIGZMessageTarget2 --------------------------------------------------------------------------------------------

bool cTSSimulator::DoMessage(void *messageIn)
{
    if (messageIn == nullptr) return false;
    void *found = nullptr;
    if (!static_cast<cIGZUnknown *>(messageIn)->QueryInterface(cIGZMessage2Standard::kIid, &found)) return false;
    auto *message = static_cast<cIGZMessage2Standard *>(found);
    bool handled = true;
    switch (message->GetType()) {
    case kMsgObjectRemoved:
        if (static_cast<int32_t>(message->GetData1()) == mObjectIndex) ++mObjectIndex;
        break;
    case kMsgGlobal3:
        mGlobals[kGlobal3] = static_cast<int16_t>(message->GetData1());
        break;
    case kMsgGlobal2:
        mGlobals[kGlobal2] = static_cast<int16_t>(message->GetData1());
        break;
    case kMsgSetGameSpeed: {
        // Answers false when the speed is already the one asked for.
        auto speed = static_cast<int32_t>(message->GetData1());
        if (GetGameSpeed() != speed)
            SetGameSpeed(static_cast<int16_t>(speed), true);
        else
            handled = false;
        break;
    }
    case kMsgSetPaused:
        if (message->GetData1())
            Pause(true);
        else
            Unpause(true);
        break;
    case kMsgLotBusinessClosed:
    case kMsgLotBusinessOpened:
        if (message->HasData1()) {
            auto *state = As<ifaces::cITSGameStateController>(GetGameStateController());
            auto *lot = As<ifaces::cITSLotInfo>(state->GetNeighborhoodSubInfo());
            if (message->GetData1() == static_cast<uint32_t>(lot->GetLotNumber())) {
                if (message->GetType() == kMsgLotBusinessOpened) {
                    mBusinessInfoDirty = 1;
                } else {
                    mBusinessInfoDirty = 0;
                    ReleaseBusinessInfo();
                }
            }
        }
        break;
    default:
        handled = false;
        break;
    }
    message->Release();
    return handled;
}

// ---- cIGZSerializable ----------------------------------------------------------------------------------------------

bool cTSSimulator::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kClsid);
    stream->SetUint32(kStreamVersion);
    stream->SetUint32(0);
    stream->SetMetadata(new cRZVariant(kStreamVersion));
    for (int16_t value : mGlobals) stream->SetSint16(value);
    stream->SetSint32(mTicks);
    stream->SetSint16(static_cast<int16_t>(mObjectIndex));
    stream->SetSint32(mFunds);
    stream->SetUint32(mSeed);
    stream->SetUint32(SimRandom(SimService())->mIntegerSeed);
    stream->SetSint32(mPendingFunds);
    stream->SetSint32(mLandValue);
    stream->SetSint32(mFurnishedValue);
    stream->SetSint32(mUnfurnishedValue);
    stream->SetSint32(mArchitectureValue);
    stream->SetSint32(2);
    for (uint32_t i = 0; i < 10; ++i) stream->SetSint32(mTodaysReport->Get(i));
    for (cITSExpenseReport *report : mPastReports) {
        stream->SetSint32(2);
        for (uint32_t i = 0; i < 10; ++i) stream->SetSint32(report->Get(i));
    }
    return stream->GetError() == 0;
}

namespace {
// How many globals a stream of `version` holds (from version 0x12 on).
int GlobalCountFor(uint32_t version)
{
    static constexpr struct {
        uint32_t below;
        int count;
    } kCounts[] = {{0x40, 0x20}, {0x70, 0x21}, {0x75, 0x22}, {0x79, 0x23}, {0x7c, 0x24}, {0x7d, 0x25}, {0x8c, 0x28},
                   {0x8d, 0x2b}, {0x8e, 0x2c}, {0x92, 0x2d}, {0xa1, 0x2e}, {0xa3, 0x32}, {0xa7, 0x33}, {0xaa, 0x34},
                   {0xab, 0x35}, {0xaf, 0x36}, {0xc5, 0x37}, {0xca, 0x38}, {0xcb, 0x39}, {0xd4, 0x3a}};
    for (const auto &entry : kCounts)
        if (version < entry.below) return entry.count;
    return cTSSimulator::kGlobalCount;
}
} // namespace

bool cTSSimulator::Read(ifaces::cIGZIStream *stream)
{
    bool isGlobal = TSGlobals()->GetSimulator() == Simulator();
    uint32_t clsid = 0, version = 0, reserved = 0;
    stream->GetUint32(&clsid);
    stream->GetUint32(&version);
    stream->GetUint32(&reserved);
    stream->SetMetadata(new cRZVariant(version));

    if (version < 0x12) {
        for (int i = 0; i < 16; ++i) stream->GetSint16(&mGlobals[i]);
        int32_t speed = 0;
        stream->GetSint32(&speed);
        mGlobals[kGameSpeed] = static_cast<int16_t>(speed);
    } else {
        int count = GlobalCountFor(version);
        int16_t keep25 = mGlobals[kGlobal25];
        int16_t keepEdith = mGlobals[kEdithConfigFlags];
        for (int i = 0; i < count; ++i) stream->GetSint16(&mGlobals[i]);
        for (int i = count; i < kGlobalCount; ++i) mGlobals[i] = 0;
        mGlobals[kGlobal25] = keep25;
        mGlobals[kEdithConfigFlags] = keepEdith;
        mGlobals[kDayOfWeek] = static_cast<int16_t>(mGlobals[kDayCount] % 7);
        mGlobals[kLanguage] = static_cast<int16_t>(
            As<ifaces::TokenLanguageService>(tokens::GetSecondLanguageService())->GetLanguageId());
        cITSCommonSystem *common = GetCachedCommonSystem();
        mGlobals[kCommonSystem] = common ? static_cast<int16_t>(common->GetRegion()) : 0;
    }

    stream->GetSint32(&mTicks);
    if (mTicks < 0) mTicks = 0;
    int16_t index = 0;
    stream->GetSint16(&index);
    mObjectIndex = index;
    if (version >= 2) stream->GetSint32(&mFunds);
    if (version < 6) {
        mGlobals[kHour] = 1;
        mGlobals[kDayOfMonth] = 15;
        mFunds += 2000;
        mGlobals[kMinute] = 0;
        mGlobals[kMonth] = 6;
        mGlobals[kYear] = 1997;
    }
    cITSSimSystem *service = SimService();
    if (version >= 0xe) {
        stream->GetUint32(&mSeed);
        uint32_t seed = 0;
        stream->GetUint32(&seed);
        if (isGlobal) SimRandom(service)->Seed(seed);
    }
    if (version >= 0xf)
        stream->GetSint32(&mPendingFunds);
    else
        mPendingFunds = 0;
    if (version < 0x11) {
        mGlobals[kHour] = 5;
        mGlobals[kMinute] = 55;
        mGlobals[kStoredClockState] = static_cast<int16_t>(GetClockState());
        SetActiveFamilyFunds(mFunds);
    }
    if (version < 0x15) {
        mGlobals[kSavedSpeed] = -1;
        mGlobals[kPaused] = mGlobals[kGameSpeed] == 0;
        if (mGlobals[kGameSpeed] == 0) mGlobals[kGameSpeed] = 2;
    }
    if (version >= 0x25) {
        stream->GetSint32(&mLandValue);
        stream->GetSint32(&mFurnishedValue);
        if (version >= 0xad)
            stream->GetSint32(&mUnfurnishedValue);
        else
            mUnfurnishedValue = 0;
        stream->GetSint32(&mArchitectureValue);
    } else {
        mLandValue = 4500;
        mArchitectureValue = 0;
        mFurnishedValue = 0;
        mUnfurnishedValue = 0;
    }
    if (version >= 0x26) {
        auto readReport = [stream](cITSExpenseReport *report) {
            int32_t kind = 0;
            stream->GetSint32(&kind);
            uint32_t count = kind == 1 ? 8 : kind == 0 ? 7 : 10;
            for (uint32_t i = 0; i < count; ++i) {
                int32_t amount = 0;
                stream->GetSint32(&amount);
                report->Set(i, amount);
            }
        };
        readReport(mTodaysReport);
        for (cITSExpenseReport *report : mPastReports) readReport(report);
    }
    if (version < 0x34) ResetSimulationState();
    if (version < 0xcb) mGlobals[kBugJarDecay] = 1;
    service->SetFlagF4(mGlobals[kBugJarDecay] != 0);
    int16_t speed = mGlobals[kGameSpeed];
    SetGameSpeed(static_cast<uint16_t>(speed - 2) <= 2 ? speed : int16_t(2), isGlobal);
    mGlobals[kDaysPerMonth] = 30;
    if (isGlobal) {
        service->SetFreeWill(mGlobals[kFreeWill] != 0);
        service->SetFlagA9(mGlobals[kAgingAllowed] != 0);
        ApplyCommandLine();
        mBusinessInfoDirty = 1;
        ReleaseBusinessInfo();
    }
    return stream->GetError() == 0;
}

uint32_t cTSSimulator::GetGZCLSID() { return kClsid; }

// ---- life cycle ----------------------------------------------------------------------------------------------------

void cTSSimulator::Init()
{
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    Reset();
    if (cITSSimSystem *service = SimService()) mSeed = SimRandom(service)->mIntegerSeed;

    nTSSG::RegisterCheatIfTestingEnabled(cFBACheat::Create());
    nGZCommandParser::cICommand *ageCheat = cAgeSimsCheat::Create();
    RZAutoRef cheats{nullptr};
    GetService(cITSCheatSystem::kClsid, cITSCheatSystem::kIid, cheats);
    if (cheats.mObject) static_cast<cITSCheatSystem *>(cheats.mObject)->AddCommand(ageCheat);
    cheats.ReleaseObject();
}

void cTSSimulator::Shutdown()
{
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    if (mAttachment) mAttachment->Release();
    mAttachment = nullptr;
    ReleaseAndClear(mTodaysReport);
    for (cITSExpenseReport *report : mPastReports)
        if (report) report->Release();
    mPastReports.clear();
    ReleaseBusinessInfo();
}

void cTSSimulator::Reset()
{
    for (int16_t &global : mGlobals) global = 0;
    mGlobals[kGameSpeed] = 2;
    mGlobals[kMinute] = 0;
    mObjectIndex = 0;
    mTicks = 0;
    mFunds = 2000;
    mPendingFunds = 0;
    mGlobals[kHour] = 8;
    mGlobals[kDayOfMonth] = 15;
    mGlobals[kMonth] = 6;
    mGlobals[kYear] = 1997;
    mGlobals[kStoredClockState] = static_cast<int16_t>(GetClockState());
    mGlobals[kSavedSpeed] = -1;
    mGlobals[kDaysPerMonth] = 30;
    mGlobals[kLanguage] = static_cast<int16_t>(
        As<ifaces::TokenLanguageService>(appinit::GetLanguageService())->GetLanguageId());
    cITSCommonSystem *common = GetCachedCommonSystem();
    mGlobals[kCommonSystem] = common ? static_cast<int16_t>(common->GetRegion()) : 0;
    uint32_t options = appinit::GetOptionMask();
    mGlobals[kOptionMaskLow] = static_cast<int16_t>(options);
    mGlobals[kOptionMaskHigh] = static_cast<int16_t>(options >> 16);
    mGlobals[kFreeWill] = 1;
    mGlobals[kAgingAllowed] = 1;
    mGlobals[kBugJarDecay] = 1;
    SetGameSpeed(2, true);

    RZAutoRef settings{nullptr};
    GetService(kSettingsService, kPropertySetIid, settings);
    gz::AnyUint32 flags(0);
    {
        GZServiceString key(kEdithConfigFlagsKey);
        // (A missing settings service crashes the original here, and ours.)
        Settings(settings)->GetPropertyValue(&key, &flags);
    }
    mGlobals[kEdithConfigFlags] = static_cast<int16_t>(flags.mValue);
    mBusinessInfoDirty = 1;
    ReleaseBusinessInfo();
    settings.ReleaseObject();
}

bool cTSSimulator::ResetForNewLot()
{
    Reset();
    ApplyCommandLine();
    return true;
}

// ---- the simulation loop -------------------------------------------------------------------------------------------

uint32_t(__cdecl *gTSSimulatorClockFirstOverride)() = nullptr;
uint32_t(__cdecl *gTSSimulatorClockAfterOverride)() = nullptr;
uint32_t(__cdecl *gTSSimulatorBudgetElapsedOverride)() = nullptr;

int32_t cTSSimulator::Simulate()
{
    cITSGlobals *globals = TSGlobals();
    ifaces::GscObjectTable *objects = globals->GetObjectTable();
    objects->BeginFrame();

    // A sleeping household runs at speed 4 until someone wakes; the speed before is kept in kSavedSpeed.
    if (objects->AnyoneAwake()) {
        if (!IsPaused() && mGlobals[kSavedSpeed] >= 0) {
            mLastTimerTicks = 0;
            mTickBudget = 0;
            SetGameSpeed(mGlobals[kSavedSpeed], true);
            mGlobals[kSavedSpeed] = -1;
            UpdateTimerRate();
        }
    } else if (mGlobals[kSavedSpeed] < 0) {
        int16_t speed = mGlobals[kGameSpeed];
        mLastTimerTicks = 0;
        mTickBudget = 0;
        SetGameSpeed(4, true);
        mGlobals[kSavedSpeed] = speed;
        UpdateTimerRate();
    }
    // Slot 5 is a folded bare ret; call GetRouteManager() twice to match the original's getter-call sequence.
    if (globals->GetRouteManager()) static_cast<cITSRouteManager *>(globals->GetRouteManager())->NoOp();

    nTSSG::cICustomAnimTimer2 *timer = AnimationTimer();
    if (!IsPaused() && !AsTimer(timer)->IsRunning()) AsTimer(timer)->Start();

    float sum = 0.0f;
    for (uint32_t ticks : mTicksPerFrame) sum += static_cast<float>(ticks);
    int32_t average = static_cast<int32_t>(sum / static_cast<float>(kRingSize));

    int32_t now = gTSSimulatorClockFirstOverride ? static_cast<int32_t>(gTSSimulatorClockFirstOverride())
                                                 : AsTimer(timer)->GetTicks();
    mTickBudget = mLastTimerTicks ? mTickBudget + (now - mLastTimerTicks) : kMillisecondsPerTick;
    mLastTimerTicks = now;
    int32_t owed = mTickBudget / kMillisecondsPerTick;
    float catchUp = static_cast<float>(std::ceil(static_cast<float>(owed) * 0.25f));
    int32_t steps = static_cast<int32_t>(catchUp + static_cast<float>(average));
    if (steps < 0) steps = 0;
    int16_t oldSpeed = mGlobals[kGameSpeed];
    if (steps > kMaxTicksPerFrame) {
        steps = kMaxTicksPerFrame;
        if (mTickBudget > kMaxTickBudget) mTickBudget = kMaxTickBudget;
    }
    if (!mObjectsDone || mGlobals[kPaused] != 0) steps = 1;

    mFrameWatch.Restart();
    uint32_t ran = 0;
    int32_t step = 0;
    bool done;
    do {
        ++step;
        done = step >= steps;
        uint8_t flags = 0;
        if (IsPaused())
            flags = kTickPaused;
        else if (step == 1 || owed <= 0 || !mObjectsDone)
            flags = kTickAnimate;
        if ((owed >= 0 && steps > 0) || !mObjectsDone) flags |= kTickSimulate;
        mTickFlags = flags;

        if ((flags & kTickAnimate) && mObjectsDone) {
            timer->SetMaxStep(timer->GetMaxDelta());
            now = gTSSimulatorClockAfterOverride ? static_cast<int32_t>(gTSSimulatorClockAfterOverride())
                                                 : AsTimer(timer)->Update();
            mTickBudget = mLastTimerTicks ? mTickBudget + (now - mLastTimerTicks) : kMillisecondsPerTick;
            mLastTimerTicks = now;
        }
        owed = mTickBudget / kMillisecondsPerTick;
        AdvanceTime();
        if (!mObjectsDone) {
            done = true;
        } else if (flags & kTickSimulate) {
            ++ran;
            mTickBudget -= kMillisecondsPerTick;
        }
        const uint32_t elapsed = gTSSimulatorBudgetElapsedOverride ? gTSSimulatorBudgetElapsedOverride()
                                                                   : mFrameWatch.Elapsed();
        if (elapsed > kMaxFrameMilliseconds) done = true;
        if (mGlobals[kBreakTicks] != 0) {
            done = true;
            mGlobals[kBreakTicks] = 0;
        }
    } while (!done);

    if (oldSpeed != mGlobals[kGameSpeed]) SendSimMessage(kMsgGameSpeedChanged, 0);

    if (!IsPaused() && mObjectsDone) {
        // ORIGINAL-BUG: the index may reach kRingSize, and that write lands on the index itself (the field after the ring).
        if (static_cast<uint32_t>(mTicksPerFrameIndex) == kRingSize)
            mTicksPerFrameIndex = static_cast<int32_t>(ran);
        else
            mTicksPerFrame[mTicksPerFrameIndex] = ran;
        ++mTicksPerFrameIndex;
        mTickFlags = kTickAnimate | kTickSimulate;
        if (static_cast<uint32_t>(mTicksPerFrameIndex) > kRingSize) mTicksPerFrameIndex = 0;
    } else {
        mTickFlags = kTickAnimate | kTickSimulate;
    }
    return step;
}

bool cTSSimulator::RunObjects()
{
    bool paused = IsPaused();
    ifaces::GscObjectTable *objects = TSGlobals()->GetObjectTable();
    int32_t count = objects->GetObjectCount();
    if (mObjectIndex == 0) mObjectIndex = 1;
    for (; mObjectIndex <= count; ++mObjectIndex) {
        auto *object = static_cast<ifaces::cTSObject *>(objects->FindObject(mObjectIndex));
        if (object == nullptr || object->TestFlags(kObjectSkipped)) continue;

        if (objects->TestObjectFlag(mObjectIndex, kObjectInError)) {
            if (object->GetTreeSim()->GetErrorCode() != 0) {
                object->CancelAction(0);
                mObjectsDone = 0;
                return false;
            }
            objects->NotifyObjectError(mObjectIndex, kObjectInError, 0);
        }
        if (!objects->TestObjectFlag(mObjectIndex, kObjectRuns)) continue;
        if (paused && !objects->TestObjectFlag(mObjectIndex, kObjectRunsPaused)) continue;

        int32_t resets = objects->UnidentifiedSlot73(mObjectIndex);
        if ((object->GetAttribute(kAttributeSleepFlags) & 7) == 0) {
            uint8_t flags = mTickFlags;
            if (resets < 1) {
                uint32_t simulate = (flags & kTickSimulate) || paused;
                const bool ok = object->RunToCompletion(mTicks, simulate, flags & kTickAnimate) != 0;
                object->UpdateEffectQueue();
                object->TickAlarms();
                if (!ok) {
                    mObjectsDone = 0;
                    return false;
                }
                if (object->GetTreeSim()->GetErrorCode() != 0) {
                    object->CancelAction(0);
                    return false;
                }
            } else {
                if ((flags & kTickSimulate) || paused) {
                    objects->NotifyObjectReset(mObjectIndex, resets - 1);
                    object->UpdateEffectQueue();
                    object->TickAlarms();
                }
                if ((mTickFlags & kTickAnimate) && object->IsWalkPending())
                    As<ifaces::cIEdithObject>(object->GetEdithObject())->OnRunStarting(mTicks);
            }
        }
        if (mNewHour && mGlobals[kGlobal37] == 0) {
            mGlobals[kGlobal38] += object->GetAttribute(kAttributeHourlyA);
            mGlobals[kGlobal39] += object->GetAttribute(kAttributeHourlyB);
        }
    }
    if (!paused && mGlobals[kGlobal52] != 0) --mGlobals[kGlobal52];
    mObjectIndex = 0;
    mObjectsDone = 1;
    return !paused;
}

bool cTSSimulator::AdvanceTime()
{
    if (mPendingFunds) {
        mFunds += mPendingFunds;
        mPendingFunds = 0;
    }

    // The objects run on the simulator's own random sequence.
    cRZRandom *random = SimRandom(SimService());
    uint32_t saved = random->mIntegerSeed;
    random->Seed(mSeed);
    bool ran = RunObjects();
    mSeed = random->mIntegerSeed;
    random->Seed(saved);
    bool quiet = !ran;

    uint32_t message = 0;
    mNewHour = 0;
    cITSGlobals *globals = TSGlobals();
    ifaces::GscObjectTable *objects = globals->GetObjectTable();
    if (ran && (mTickFlags & kTickSimulate)) {
        int32_t ticks = ++mTicks;
        if (static_cast<uint8_t>(mGlobals[kClockMode]) & 2) {
            message = ticks % 60 == 0 ? kMsgSixtyTicks : 0;
        } else {
            mGlobals[kSubMinute] += 2;
            if (mGlobals[kSubMinute] >= 60) {
                ++mGlobals[kMinute];
                mGlobals[kSubMinute] -= 60;
                message = kMsgNewMinute;
                if (objects) objects->NewMinute();
                if (mGlobals[kMinute] >= 60) {
                    ++mGlobals[kHour];
                    mGlobals[kMinute] -= 60;
                    message = kMsgNewHour;
                    mNewHour = 1;
                    if (auto *day = GetBusinessDay()) ++day->mHours;
                    if (objects) objects->NewHour();
                    if (mGlobals[kHour] >= 24) {
                        StartNewDay(globals, objects);
                        message = kMsgNewDay;
                    }
                }
            }
        }
        static_cast<cITSRouteManager *>(globals->GetRouteManager())->ResetRouteTime();
    }
    if (objects->TickEnded(quiet)) {
        mTickBudget = 0;
        mLastTimerTicks = 0;
    }
    if (message != 0) SendSimMessage(message, 0);
    if (mNewHour) {
        SetClockState(static_cast<int32_t>(GetClockState()));
    }
    if (cITSWantSimulator *wants = globals->GetWantFearService()) wants->Update();
    return quiet;
}

// Inlined in AdvanceTime: the day rolls over.
void cTSSimulator::StartNewDay(cITSGlobals *globals, ifaces::GscObjectTable *objects)
{
    ++mGlobals[kDayCount];
    mGlobals[kHour] -= 24;
    mGlobals[kDayOfWeek] = static_cast<int16_t>(mGlobals[kDayCount] % 7);
    ++mGlobals[kDayOfMonth];
    objects->NewDay();
    As<cITSFamilyManager>(globals->GetFamilyManager())->ReportStatistics();

    // ORIGINAL-BUG: the reports shift in ascending order, so all four older days become the old yesterday's report, and
    // yesterday's slot then shares today's report, which is cleared at once.
    for (size_t day = 0; day + 1 < kPastReports; ++day) AssignReport(mPastReports[day + 1], mPastReports[day]);
    AssignReport(mPastReports[0], mTodaysReport);
    mTodaysReport->Clear();
    if (cITSBusinessInfo *business = GetBusinessInfo()) business->StartNewDay();

    if (mGlobals[kDayOfMonth] > 30) {
        mGlobals[kDayOfMonth] = 1;
        ++mGlobals[kMonth];
        if (mGlobals[kMonth] >= 13) {
            ++mGlobals[kYear];
            mGlobals[kMonth] = 1;
        }
        mGlobals[kDaysPerMonth] = 30;
    }
}

// ---- funds and globals ---------------------------------------------------------------------------------------------

void cTSSimulator::NotifyFundsChanged(bool quiet)
{
    if (quiet) return;
    cGZMessage message{};
    message.mId = kMsgFundsChanged;
    message.mData1 = static_cast<uint32_t>(mFunds + mPendingFunds);
    GetMessageServer()->MessagePost(&message, false);
}

uint8_t cTSSimulator::GetTickFlags() { return mTickFlags; }

int16_t cTSSimulator::GetGlobal(int32_t index) { return mGlobals[static_cast<int16_t>(index)]; }

void cTSSimulator::SetGlobal(int16_t index, int16_t value)
{
    // Global 19 and global 55 only change through SetGlobals19And55.
    if (index == kGlobal19 || index == kGlobal55) return;
    mGlobals[index] = value;
    if (index != kEdithConfigFlags) return;
    RZAutoRef settings{nullptr};
    GetService(kSettingsService, kPropertySetIid, settings);
    {
        GZServiceString key(kEdithConfigFlagsKey);
        gz::AnyUint32 flags(static_cast<uint32_t>(static_cast<int32_t>(value)));
        Settings(settings)->SetProperty(&key, &flags);
    }
    settings.ReleaseObject();
}

int16_t *cTSSimulator::GetGlobalPtr(int32_t index) { return &mGlobals[static_cast<int16_t>(index)]; }

int32_t cTSSimulator::GetSimulationTicks() { return mTicks; }

void cTSSimulator::ApplyCommandLine()
{
    cITSSimSystem *service = SimService();
    if (service) {
        service->SetFreeWill(mGlobals[kFreeWill] != 0);
        service->SetFlagA9(mGlobals[kAgingAllowed] != 0);
    }

    uint16_t flags = 0;
    if (TSGlobals()->TestingCheatsEnabled()) {
        cIGZCmdLine *commandLine = RZFramework()->CommandLine();
        cRZString value;
        if (commandLine->IsSwitchPresent(cRZString("demo"))) flags |= kDemo;
        if (commandLine->IsSwitchPresent(cRZString("noVisitors"))) flags |= kNoVisitors;
        if (commandLine->IsSwitchPresent(cRZString("noStrays"))) flags |= kNoStrays;
        if (commandLine->IsSwitchPresent(cRZString("noNPCs"))) flags |= kNoNpcs;
        if (commandLine->IsSwitchPresent(cRZString("edithDebug"))) flags |= kEdithDebug;
        if (commandLine->IsSwitchPresent(cRZString("personalitydemo"))) flags |= kPersonalityDemo;
        if (commandLine->IsSwitchPresent(cRZString("nolottutorial"))) mGlobals[kEdithConfigFlags] |= 3;
        // Precondition: sim service exists when testing cheats and command-line flags run.
        if (commandLine->IsSwitchPresent(cRZString("nofreewill")))
            service->SetFreeWill(false);
        if (commandLine->IsSwitchPresent(cRZString("fullObjectErrors"), value, true) && value.IsEqual("off", -1, true))
            service->SetFlagAD(false);
    }
    mGlobals[kCommandLineFlags] = static_cast<int16_t>(flags);

    RZAutoRef settings{nullptr};
    GetService(kSettingsService, kPropertySetIid, settings);
    gz::AnyUint32 visitors(1);
    {
        GZServiceString key("maxNumOfVisitingSims");
        Settings(settings)->GetPropertyValue(&key, &visitors);
    }
    mGlobals[kMaxVisitors] = static_cast<int16_t>(visitors.mValue);
    settings.ReleaseObject();
}

// ---- speed and pause -----------------------------------------------------------------------------------------------

void cTSSimulator::SetGameSpeed(int16_t speed, bool notify)
{
    mGlobals[kGameSpeed] = speed;
    mTickBudget = 0;
    mLastTimerTicks = 0;
    if (notify) SendSimMessage(kMsgGameSpeedChanged, 0);
    UpdateTimerRate();
    if (mGlobals[kSavedSpeed] >= 0) mGlobals[kSavedSpeed] = speed;
}

int32_t cTSSimulator::GetGameSpeed() { return mGlobals[kGameSpeed]; }

int32_t cTSSimulator::GetValueB8() { return mUnidentifiedB8; }

void cTSSimulator::SetValueB8(int32_t value) { mUnidentifiedB8 = value; }

void cTSSimulator::Pause(bool notify)
{
    if (IsPaused()) return;
    mGlobals[kPaused] = 1;
    if (notify) SendSimMessage(kMsgGameSpeedChanged, 0);
    UpdateTimerRate();
}

void cTSSimulator::Unpause(bool notify)
{
    nTSSG::cICustomAnimTimer2 *timer = AnimationTimer();
    // Also restarts a timer that stopped while the game was not paused.
    if (!IsPaused() && (timer == nullptr || AsTimer(timer)->IsRunning())) return;
    mGlobals[kPaused] = 0;
    if (notify) SendSimMessage(kMsgGameSpeedChanged, 0);
    UpdateTimerRate();
    mTickBudget = 0;
    mLastTimerTicks = 0;
}

bool cTSSimulator::IsPaused() { return mGlobals[kPaused] != 0; }

int32_t cTSSimulator::GetGlobal19() { return mGlobals[kGlobal19]; }

void cTSSimulator::SetGlobals19And55(int16_t g19, int16_t g55)
{
    mGlobals[kGlobal19] = g19;
    mGlobals[kGlobal55] = g55;
}

int32_t cTSSimulator::GetFamilyFunds() { return mFunds + mPendingFunds; }

void cTSSimulator::SetActiveFamilyFunds(int32_t funds)
{
    mPendingFunds = funds - mFunds;
    StoreFunds(funds);
    if (TSGlobals()->GetSimulator() == Simulator()) NotifyFundsChanged(false);
}

// ---- lot value counters --------------------------------------------------------------------------------------------

void cTSSimulator::SetValueA4(int32_t value)
{
    mUnfurnishedValue = value;
    StoreThousands(kValueA4A8High, kValueA4A8Low, mUnfurnishedValue + mFurnishedValue);
}

void cTSSimulator::SetValueA8(int32_t value)
{
    mFurnishedValue = value;
    StoreThousands(kValueA4A8High, kValueA4A8Low, mUnfurnishedValue + mFurnishedValue);
}

int32_t cTSSimulator::GetValueA4() { return mUnfurnishedValue; }

int32_t cTSSimulator::GetValueA8() { return mFurnishedValue; }

int32_t cTSSimulator::GetValueA4PlusA8() { return mUnfurnishedValue + mFurnishedValue; }

int32_t cTSSimulator::GetValueAC() { return mArchitectureValue; }

void cTSSimulator::SetValueAC(int32_t value) { mArchitectureValue = value; }

int32_t cTSSimulator::GetValueA0() { return mLandValue; }

void cTSSimulator::SetValueA0(int32_t value)
{
    mLandValue = value;
    StoreThousands(kValueA0High, kValueA0Low, value);
}

int32_t cTSSimulator::GetLotValue(bool applyOwnerScale)
{
    cITSCatalog *catalog = GetCachedCatalog();
    auto *state = As<ifaces::cITSGameStateController>(GetGameStateController());
    float scale = catalog->GetValueScale();
    int32_t value = static_cast<int32_t>(static_cast<float>(mArchitectureValue) * scale) + mFurnishedValue +
                    mUnfurnishedValue + mLandValue;
    if (!applyOwnerScale) return value;

    if (state->GetNeighborhoodInfo() &&
        state->GetNeighborhoodInfo()->GetKind() == 2 &&
        state->GetNeighborhoodSubInfo()) {
        switch (As<ifaces::cITSLotInfo>(state->GetNeighborhoodSubInfo())->GetLotType()) {
        case 0:
        case 3: {
            // The tuning table is asked for twice: once to test it, once to read from it.
            cITSSimSystem *service = SimService();
            if (service && service->GetNeighborhoodConstants()) {
                float multiplier = 1.0f;
                auto *table = static_cast<cTSNeighborhoodConstants *>(service->GetNeighborhoodConstants());
                table->GetFloat(kOwnedLotValueFloatId, &multiplier);
                value = static_cast<int32_t>(static_cast<float>(value) * multiplier);
            }
            break;
        }
        case 2:
            value = 0;
            break;
        default:
            break;
        }
    }
    // Precondition: a lot is always active when computing lot value here.
    return value + ComputeBusinessLotValue(As<ifaces::cITSLotInfo>(state->GetNeighborhoodSubInfo())->GetLotNumber());
}

// ---- the calendar --------------------------------------------------------------------------------------------------

void cTSSimulator::SetDateTime(int16_t hour, int16_t minute, int16_t dayOfWeek, int16_t dayOfMonth, int16_t month,
                               int16_t year)
{
    bool hourChanged = false;
    if (static_cast<uint16_t>(hour) <= 23) {
        mGlobals[kHour] = hour;
        hourChanged = true;
    }
    if (static_cast<uint16_t>(minute) <= 59) mGlobals[kMinute] = minute;
    if (static_cast<uint16_t>(dayOfWeek) <= 6) {
        int16_t day = mGlobals[kDayCount];
        while (day % 7 != dayOfWeek) ++day;
        mGlobals[kDayCount] = day;
        mGlobals[kDayOfWeek] = dayOfWeek;
    }
    if (static_cast<uint16_t>(month - 1) <= 11) mGlobals[kMonth] = month;
    if (year > 0) mGlobals[kYear] = year;
    mGlobals[kDaysPerMonth] = 30;
    if (dayOfMonth >= 1) mGlobals[kDayOfMonth] = dayOfMonth < 30 ? dayOfMonth : int16_t(30);

    cRZMessage2Standard *message = new cRZMessage2Standard;
    message->AddRef();
    message->SetType(kMsgNewMinute);
    message->SetData1(0);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
    if (hourChanged) {
        SetClockState(static_cast<int32_t>(GetClockState()));
        message->SetType(kMsgNewHour);
        message->SetData1(0);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
    }
    message->Release();
}

void cTSSimulator::ResetSimulationState()
{
    mTodaysReport->Clear();
    for (cITSExpenseReport *report : mPastReports) report->Clear();
    mGlobals[kDayCount] = 0;
}

uint16_t cTSSimulator::NextLinkId()
{
    uint16_t id = mGlobals[kNextLinkId] ? static_cast<uint16_t>(mGlobals[kNextLinkId]) : uint16_t(1);
    mGlobals[kNextLinkId] = static_cast<int16_t>(id + 1);
    return id;
}

// ---- expenses ------------------------------------------------------------------------------------------------------

void cTSSimulator::Spend(uint32_t category, int32_t amount)
{
    int32_t funds = mFunds - amount + mPendingFunds;
    mPendingFunds = funds - mFunds;
    mTodaysReport->Add(category, amount);
    BusinessDay *day = GetBusinessDay();
    if (day && day->mReport) day->mReport->Add(category, amount);
    StoreFunds(funds);
    NotifyFundsChanged(false);
}

void cTSSimulator::GetTodaysExpenses(cITSExpenseReport *out)
{
    if (out && mTodaysReport) out->CopyFrom(mTodaysReport);
}

void cTSSimulator::GetPastExpenses(uint32_t daysAgo, cITSExpenseReport *out)
{
    // Check bounds before indexing (0x481a90 reads mPastReports[daysAgo] before checking daysAgo < kPastReports).
    if (out == nullptr || daysAgo >= kPastReports) return;
    if (cITSExpenseReport *report = mPastReports[daysAgo]) out->CopyFrom(report);
}

void cTSSimulator::GetThreeDayExpenses(cITSExpenseReport *out)
{
    for (uint32_t category = 0; category < 10; ++category)
        out->Set(category, mPastReports[0]->Get(category) + mPastReports[1]->Get(category) +
                               mTodaysReport->Get(category));
}

// ---- the clock -----------------------------------------------------------------------------------------------------

int32_t cTSSimulator::GetStoredClockState() { return GetGlobal(kStoredClockState); }

void cTSSimulator::SetClockState(int32_t state)
{
    if (mGlobals[kStoredClockState] == state) return;
    mGlobals[kStoredClockState] = static_cast<int16_t>(state);
    SendSimMessage(kMsgClockStateChanged, static_cast<uint32_t>(state));
}

uint32_t cTSSimulator::GetClockState()
{
    int16_t hour = mGlobals[kHour];
    if (hour < 6) return kNight;
    if (hour < 7) return kDawn;
    if (hour < 18) return kDay;
    if (hour < 19) return kDusk;
    return kNight;
}

int32_t cTSSimulator::DaysSince(int32_t year, int32_t month, int32_t day)
{
    return DayNumber(mGlobals[kYear], mGlobals[kMonth], mGlobals[kDayOfMonth]) - DayNumber(year, month, day);
}

void cTSSimulator::AdvanceCounters(int32_t delta)
{
    if (mLastTimerTicks) mLastTimerTicks += delta;
    if (mTickBudget) mTickBudget += delta;
}

cIGZUnknown *cTSSimulator::GetAttachment() { return mAttachment; }

void cTSSimulator::SetAttachment(cIGZUnknown *object)
{
    if (mAttachment == object) return;
    if (object) object->AddRef();
    if (mAttachment) mAttachment->Release();
    mAttachment = object;
}

// ---- helpers -------------------------------------------------------------------------------------------------------

void cTSSimulator::UpdateTimerRate()
{
    if (TSGlobals()->GetSimulator() != Simulator()) return;
    nTSSG::cICustomAnimTimer2 *timer = AnimationTimer();
    if (timer == nullptr) return;
    nGZSceneDBAnim::cIAnimTimer *clock = AsTimer(timer);

    bool paused = IsPaused();
    int32_t speed = GetGameSpeed();
    float rate = StateService()->GetLotTunable(speed);
    bool running = clock->IsRunning();
    if (paused) {
        if (running) clock->Stop();
    } else if (!running) {
        clock->Start();
    }
    float ratio = rate / clock->GetRate();
    clock->SetRate(rate);

    RZAutoRef settings{nullptr};
    GetService(kSettingsService, kPropertySetIid, settings);
    {
        GZServiceString key("animationBackgroundLoad");
        gz::AnyBoolean backgroundLoad(speed < 4);
        Settings(settings)->SetProperty(&key, &backgroundLoad);
    }
    // The frame history follows the new rate.
    for (uint32_t &ticks : mTicksPerFrame) ticks = static_cast<uint32_t>(static_cast<float>(ticks) * ratio);
    settings.ReleaseObject();
}

cITSBusinessInfo *cTSSimulator::GetBusinessInfo()
{
    if (!mBusinessInfoDirty || mBusinessInfo) return mBusinessInfo;
    mBusinessInfoDirty = 0;

    auto *state = As<ifaces::cITSGameStateController>(GetGameStateController());
    TransitionInfo transition{};
    state->GetLotTransitionInfo(&transition);
    uint32_t lotType = As<cITSGameStateControllerLotView>(state)->GetCurrentLotInfo()->GetLotType();
    if (!appinit::HasOptionBits(8)) return mBusinessInfo;
    if (!transition.mVisiting && lotType != 0) return mBusinessInfo;

    // The current lot is asked for again; there always is one here (its type was read above), so the check only
    // guards against what cannot happen.
    state = As<ifaces::cITSGameStateController>(GetGameStateController());
    ifaces::cITSLotInfo *lot = As<cITSGameStateControllerLotView>(state)->GetCurrentLotInfo();
    if (lot == nullptr) return mBusinessInfo;
    auto *context = reinterpret_cast<cITSPersistContext *>(state->GetPersistContext(kLotPersistContext));
    if (context == nullptr) return mBusinessInfo;
    PersistKey key = MakeBusinessInfoKey(lot);
    ReleaseBusinessInfo();
    void *business = nullptr;
    context->GetResource(&key, kBusinessInfoIid, &business);
    mBusinessInfo = static_cast<cITSBusinessInfo *>(business);
    return mBusinessInfo;
}

BusinessDay *cTSSimulator::GetBusinessDay()
{
    cITSBusinessInfo *businessInfo = GetBusinessInfo();
    // BusinessDayEntry (cTSBusinessInfo.h:80) and BusinessDay (cTSSimulator.h:94) share layout (mReport at +0x00).
    return businessInfo ? reinterpret_cast<BusinessDay *>(businessInfo->GetCurrentDay()) : nullptr;
}

void cTSSimulator::ReleaseBusinessInfo()
{
    if (mBusinessInfo) static_cast<cIGZUnknown *>(mBusinessInfo)->Release();
    mBusinessInfo = nullptr;
}

void cTSSimulator::StoreFunds(int32_t funds)
{
    auto tenThousands = static_cast<uint16_t>(funds / 10000);
    mGlobals[kFundsHigh] = static_cast<int16_t>(tenThousands);
    mGlobals[kFundsLow] = static_cast<int16_t>(funds - tenThousands * 10000);
}

void cTSSimulator::StoreThousands(Global high, Global low, int32_t value)
{
    auto thousands = static_cast<uint16_t>(value / 1000);
    SetGlobal(high, static_cast<int16_t>(thousands));
    SetGlobal(low, static_cast<int16_t>(value - thousands * 1000));
}

PersistKey __cdecl MakeBusinessInfoKey(ifaces::cITSLotInfo *lot)
{
    ifaces::cIGZPersistResource *resource = lot->AsPersistResource();
    int32_t number = lot->GetLotNumber();
    return PersistKey{{kBusinessInfoType, resource->GetGroup(), static_cast<uint32_t>(number), 0}};
}
