#pragma once
#include "game/import_slots.h" // the Steam callback slots d9a6fc / d9a710
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZSerializable.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZStopwatch.h"
#include "ts/PersistKey.h"
#include "ts/cTSExpenseReport.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSSimulator: the lot simulator. It owns the sim clock (hour, minute, day, month, year), the game speed and pause
// state, the family funds and the lot's value counters, the daily expense reports, and runs the objects on the lot one
// simulation tick at a time (Simulate -> AdvanceTime -> RunObjects).
//
// Faces: +0 cIGZMessageTarget2 (vtable 0xdca984), +4 cITSSimulator (vtable 0xdca99c, cIGZSerializable 0x53494d49).
// TS globals slot 3 (GetSimulator) hands out the +4 face; the factory 0x480870 returns it too.

namespace ifaces {
class cITSLotInfo;
}
class cITSBusinessInfo;
// The simulator's own interface (iid 0x7a3e555d), on the +4 face. Slot comments are the face's vtable slots.
class cITSSimulator : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0x7a3e555d;

    virtual void Init() = 0;                                  // slot 6
    virtual void Shutdown() = 0;                              // slot 7
    virtual void Reset() = 0;                                 // slot 8
    virtual bool ResetForNewLot() = 0;                        // slot 9
    virtual int32_t Simulate() = 0;                           // slot 10: the frame's ticks; returns the loop passes
    virtual bool RunObjects() = 0;                            // slot 11: one tick of every object on the lot
    virtual bool AdvanceTime() = 0;                           // slot 12: one tick of the clock, then RunObjects
    virtual void NotifyFundsChanged(bool quiet) = 0;          // slot 13
    virtual uint8_t GetTickFlags() = 0;                       // slot 14: 1 animate, 2 simulate, 4 paused
    virtual int16_t GetGlobal(int32_t index) = 0;             // slot 15
    virtual void SetGlobal(int16_t index, int16_t value) = 0; // slot 16
    virtual int16_t *GetGlobalPtr(int32_t index) = 0;         // slot 17
    virtual int32_t GetSimulationTicks() = 0;                 // slot 18
    virtual void ApplyCommandLine() = 0;                      // slot 19
    virtual void SetGameSpeed(int16_t speed, bool notify) = 0; // slot 20
    virtual int32_t GetGameSpeed() = 0;                       // slot 21
    virtual int32_t GetValueB8() = 0;                         // slot 22
    virtual void SetValueB8(int32_t value) = 0;               // slot 23
    virtual void Pause(bool notify) = 0;                      // slot 24
    virtual void Unpause(bool notify) = 0;                    // slot 25
    virtual bool IsPaused() = 0;                              // slot 26
    virtual int32_t GetGlobal19() = 0;                        // slot 27
    virtual void SetGlobals19And55(int16_t g19, int16_t g55) = 0; // slot 28
    virtual int32_t GetFamilyFunds() = 0;                     // slot 29
    virtual void SetActiveFamilyFunds(int32_t funds) = 0;     // slot 30
    virtual void SetValueA4(int32_t value) = 0;               // slot 31
    virtual void SetValueA8(int32_t value) = 0;               // slot 32
    virtual int32_t GetValueA4() = 0;                         // slot 33
    virtual int32_t GetValueA8() = 0;                         // slot 34
    virtual int32_t GetValueA4PlusA8() = 0;                   // slot 35
    virtual int32_t GetValueAC() = 0;                         // slot 36
    virtual void SetValueAC(int32_t value) = 0;               // slot 37
    virtual int32_t GetValueA0() = 0;                         // slot 38
    virtual void SetValueA0(int32_t value) = 0;               // slot 39
    virtual int32_t GetLotValue(bool applyOwnerScale) = 0;    // slot 40
    virtual void SetDateTime(int16_t hour, int16_t minute, int16_t dayOfWeek, int16_t dayOfMonth, int16_t month,
                             int16_t year) = 0;               // slot 41
    virtual void ResetSimulationState() = 0;                  // slot 42: clears the expense reports and the day count
    virtual uint16_t NextLinkId() = 0;                        // slot 43
    virtual void Spend(uint32_t category, int32_t amount) = 0; // slot 44
    virtual void GetTodaysExpenses(cITSExpenseReport *out) = 0; // slot 45
    virtual void GetPastExpenses(uint32_t daysAgo, cITSExpenseReport *out) = 0; // slot 46
    virtual void GetThreeDayExpenses(cITSExpenseReport *out) = 0; // slot 47
    virtual int32_t GetStoredClockState() = 0;                // slot 48
    virtual void SetClockState(int32_t state) = 0;            // slot 49
    virtual uint32_t GetClockState() = 0;                     // slot 50: 0 day, 1 dusk, 2 night, 3 dawn
    virtual int32_t DaysSince(int32_t year, int32_t month, int32_t day) = 0; // slot 51
    virtual void AdvanceCounters(int32_t delta) = 0;          // slot 52
    virtual cIGZUnknown *GetAttachment() = 0;                 // slot 53
    virtual void SetAttachment(cIGZUnknown *object) = 0;      // slot 54
};

namespace ifaces {
class cITSLotInfo;
}

// 0x54c9e0 (cdecl, returns the key by hidden pointer): the resource key of a lot's business info,
// {0x104f6a6e, the lot's persist group, the lot number, 0}.
PersistKey __cdecl MakeBusinessInfoKey(ifaces::cITSLotInfo *lot);

class cITSGlobals;
namespace ifaces { class GscObjectTable; }

// What cITSBusinessInfo slot 18 hands out: the business day being run.
struct BusinessDay {
    cITSExpenseReport *mReport; // +0 the day's takings and costs
    int32_t mHours;             // +4 hours open, counted by AdvanceTime
};

class cTSSimulator : public cIGZMessageTarget2, public cITSSimulator {
public:
    static constexpr uint32_t kSize = 0x130;
    static constexpr uint32_t kClsid = 0x53494d49; // 'SIMI'
    static constexpr int kGlobalCount = 60;
    static constexpr int kRingSize = 10;
    static constexpr int kPastReports = 5;

    // Steamworks' CCallback<cTSSimulator, GameOverlayActivated_t (331)>: pauses when the overlay opens and returns to
    // normal speed when it closes. Base vtable 0xdca95c, ours 0xdca970.
    class OverlayCallback {
    public:
        static constexpr int32_t kGameOverlayActivated = 331;

        OverlayCallback();
        // Declared in Steamworks order; MSVC puts the later overload first.
        virtual void Run(void *param);                                   // slot 1: 0x4820b0
        virtual void Run(void *param, bool ioFailure, uint64_t apiCall); // slot 0: 0x4820a0
        virtual int32_t GetCallbackSizeBytes() { return 12; }            // slot 2: 0x2919e0 (shared)
        virtual ~OverlayCallback();                                      // slot 3: deleting 0x4804d0

        uint8_t mFlags = 0; // +4 bit 0: registered (the Steam DLL sets it)
        int32_t mId = 0;    // +8 the callback id
    };
    static_assert(sizeof(OverlayCallback) == 0xc);

    cTSSimulator();                    // 0x480210 (only the factory)
    virtual ~cTSSimulator() noexcept;  // face0 slot 4, deleting 0x480510
    cTSSimulator(const cTSSimulator &) = delete;
    cTSSimulator &operator=(const cTSSimulator &) = delete;

    static cITSSimulator *__cdecl Create(); // 0x480870

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x481330 (face4 thunk 0x481369)
    uint32_t AddRef() override;                              // 0x192140 (shared; face4 thunk 0x4805dd)
    uint32_t Release() override;                             // 0x4819b0 (face4 thunk 0x4819c7)

    // ---- cIGZMessageTarget2 ----
    bool DoMessage(void *message) override; // 0x480680

    // ---- cIGZSerializable ----
    bool Write(ifaces::cIGZOStream *stream) override; // 0x483440
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x481380
    uint32_t GetGZCLSID() override;                   // 0x4808d0

    // ---- cITSSimulator ----
    void Init() override;
    void Shutdown() override;
    void Reset() override;
    bool ResetForNewLot() override;
    int32_t Simulate() override;
    bool RunObjects() override;
    bool AdvanceTime() override;
    void NotifyFundsChanged(bool quiet) override;
    uint8_t GetTickFlags() override;
    int16_t GetGlobal(int32_t index) override;
    void SetGlobal(int16_t index, int16_t value) override;
    int16_t *GetGlobalPtr(int32_t index) override;
    int32_t GetSimulationTicks() override;
    void ApplyCommandLine() override;
    void SetGameSpeed(int16_t speed, bool notify) override;
    int32_t GetGameSpeed() override;
    int32_t GetValueB8() override;
    void SetValueB8(int32_t value) override;
    void Pause(bool notify) override;
    void Unpause(bool notify) override;
    bool IsPaused() override;
    int32_t GetGlobal19() override;
    void SetGlobals19And55(int16_t g19, int16_t g55) override;
    int32_t GetFamilyFunds() override;
    void SetActiveFamilyFunds(int32_t funds) override;
    void SetValueA4(int32_t value) override;
    void SetValueA8(int32_t value) override;
    int32_t GetValueA4() override;
    int32_t GetValueA8() override;
    int32_t GetValueA4PlusA8() override;
    int32_t GetValueAC() override;
    void SetValueAC(int32_t value) override;
    int32_t GetValueA0() override;
    void SetValueA0(int32_t value) override;
    int32_t GetLotValue(bool applyOwnerScale) override;
    void SetDateTime(int16_t hour, int16_t minute, int16_t dayOfWeek, int16_t dayOfMonth, int16_t month,
                     int16_t year) override;
    void ResetSimulationState() override;
    uint16_t NextLinkId() override;
    void Spend(uint32_t category, int32_t amount) override;
    void GetTodaysExpenses(cITSExpenseReport *out) override;
    void GetPastExpenses(uint32_t daysAgo, cITSExpenseReport *out) override;
    void GetThreeDayExpenses(cITSExpenseReport *out) override;
    int32_t GetStoredClockState() override;
    void SetClockState(int32_t state) override;
    uint32_t GetClockState() override;
    int32_t DaysSince(int32_t year, int32_t month, int32_t day) override;
    void AdvanceCounters(int32_t delta) override;
    cIGZUnknown *GetAttachment() override;
    void SetAttachment(cIGZUnknown *object) override;

    // ---- members the original calls (non-virtual, __thiscall on the +0 face) ----
    void UpdateTimerRate();              // 0x481040: the animation timer's rate and run state from speed and pause
    cITSBusinessInfo *GetBusinessInfo(); // 0x4808e0: the lot's cITSBusinessInfo, looked up again after a lot change
    BusinessDay *GetBusinessDay();       // 0x480a00: the business info's current day (slot 18), or null

    cITSSimulator *Simulator() { return this; }
    cIGZMessageTarget2 *MessageTarget() { return this; }

    // Indices into mGlobals the simulator itself uses.
    enum Global : int16_t {
        kHour = 0,
        kDayOfMonth = 1,
        kGlobal2 = 2,          // message 0x9b
        kGlobal3 = 3,          // message 0x93
        kStoredClockState = 4,
        kMinute = 5,
        kSubMinute = 6,
        kMonth = 7,
        kYear = 8,
        kBreakTicks = 11,      // set by objects: ends this frame's ticks
        kFundsLow = 13,        // funds % 10000
        kFundsHigh = 14,       // funds / 10000
        kLanguage = 15,
        kGameSpeed = 16,
        kPaused = 17,
        kSavedSpeed = 18,      // the speed before the sleep fast-forward, -1 when none
        kGlobal19 = 19,
        kOptionMaskLow = 20,
        kCommonSystem = 24,
        kGlobal25 = 25,
        kDayCount = 28,
        kDaysPerMonth = 29,
        kFreeWill = 30,
        kCommandLineFlags = 33,
        kDayOfWeek = 34,
        kNextLinkId = 36,
        kGlobal37 = 37,
        kGlobal38 = 38,
        kGlobal39 = 39,
        kAgingAllowed = 42,
        kValueA0High = 46,
        kValueA0Low = 47,
        kValueA4A8High = 48,
        kValueA4A8Low = 49,
        kMaxVisitors = 50,
        kClockMode = 51,       // bit 2: the clock does not run; message 0xe2 every sixty ticks instead
        kGlobal52 = 52,
        kEdithConfigFlags = 53,
        kGlobal55 = 55,
        kBugJarDecay = 57,
        kOptionMaskHigh = 58,
    };

    // Inlined in the original.
    void ReleaseBusinessInfo();
    void StartNewDay(cITSGlobals *globals, ifaces::GscObjectTable *objects); // AdvanceTime's day rollover
    void StoreFunds(int32_t funds);                              // globals kFundsHigh / kFundsLow
    void StoreThousands(Global high, Global low, int32_t value); // through SetGlobal

    // +0x00 / +0x04: the two faces
    OverlayCallback mOverlayCallback;               // 0x08
    volatile int32_t mRefs = 0;                     // 0x14
    MessageIdSet mMessageIds;                       // 0x18
    int16_t mGlobals[kGlobalCount] = {};            // 0x20
    int32_t mFunds = 0;                             // 0x98
    int32_t mPendingFunds = 0;                      // 0x9c the funds change not yet in mFunds
    int32_t mTicks = 0;                             // 0xa0
    int32_t mLandValue = 0;                         // 0xa4
    int32_t mUnfurnishedValue = 0;                  // 0xa8
    int32_t mFurnishedValue = 0;                    // 0xac
    int32_t mArchitectureValue = 0;                 // 0xb0
    uint32_t mSeed = 0;                             // 0xb4 the sim random generator's seed between ticks
    // UNKNOWN: exposed via GetValueB8/SetValueB8 (slots 22/23, 0x247f70/0x482520); no other readers in sim-core
    int32_t mUnidentifiedB8 = 0;                    // 0xb8
    cIGZUnknown *mAttachment = nullptr;             // 0xbc
    int32_t mLastTimerTicks = 0;                    // 0xc0 the animation timer's ticks at the last frame
    int32_t mTickBudget = 0;                        // 0xc4 milliseconds not yet simulated
    cRZStopwatch mFrameWatch;                       // 0xc8 mode 4 (milliseconds)
    uint8_t mNewHour = 0;                           // 0xe0 this tick started a new hour
    uint8_t mObjectsDone = 1;                       // 0xe1 the last RunObjects reached the end of the table
    uint8_t mTickFlags = 0;                         // 0xe2
    uint8_t mUnidentifiedE3 = 0;                    // 0xe3 never touched (the original leaves it uninitialised)
    uint32_t mTicksPerFrame[kRingSize];             // 0xe4 ticks run in each of the last ten frames
    int32_t mTicksPerFrameIndex = 0;                // 0x10c
    std::vector<cITSExpenseReport *> mPastReports;  // 0x110 the last five days, newest first
    cITSExpenseReport *mTodaysReport = nullptr;     // 0x11c
    int32_t mObjectIndex = 0;                       // 0x120 RunObjects' position in the object table
    uint8_t mBusinessInfoDirty = 1;                 // 0x124
    cITSBusinessInfo *mBusinessInfo = nullptr;      // 0x128 cITSBusinessInfo
    uint32_t mUnidentified12c = 0;                  // 0x12c never touched
};

static_assert(sizeof(cTSSimulator) == cTSSimulator::kSize);
static_assert(offsetof(cTSSimulator, mOverlayCallback) == 0x08);
static_assert(offsetof(cTSSimulator, mRefs) == 0x14);
static_assert(offsetof(cTSSimulator, mMessageIds) == 0x18);
static_assert(offsetof(cTSSimulator, mGlobals) == 0x20);
static_assert(offsetof(cTSSimulator, mFunds) == 0x98);
static_assert(offsetof(cTSSimulator, mTicks) == 0xa0);
static_assert(offsetof(cTSSimulator, mLandValue) == 0xa4);
static_assert(offsetof(cTSSimulator, mSeed) == 0xb4);
static_assert(offsetof(cTSSimulator, mAttachment) == 0xbc);
static_assert(offsetof(cTSSimulator, mLastTimerTicks) == 0xc0);
static_assert(offsetof(cTSSimulator, mFrameWatch) == 0xc8);
static_assert(offsetof(cTSSimulator, mNewHour) == 0xe0);
static_assert(offsetof(cTSSimulator, mTickFlags) == 0xe2);
static_assert(offsetof(cTSSimulator, mTicksPerFrame) == 0xe4);
static_assert(offsetof(cTSSimulator, mTicksPerFrameIndex) == 0x10c);
static_assert(offsetof(cTSSimulator, mPastReports) == 0x110);
static_assert(offsetof(cTSSimulator, mTodaysReport) == 0x11c);
static_assert(offsetof(cTSSimulator, mObjectIndex) == 0x120);
static_assert(offsetof(cTSSimulator, mBusinessInfoDirty) == 0x124);
static_assert(offsetof(cTSSimulator, mBusinessInfo) == 0x128);

// Test-control clock overrides (host/control_seed.cpp under TS2HOST_SEED, null otherwise): mirrors the
// original 0x4827b0 call-site redirects (0x482a74, 0x482be0, 0x482c4a) so scripted runs keep a fixed virtual
// tick clock when our cTSSimulator is in effect.
extern uint32_t(__cdecl *gTSSimulatorClockFirstOverride)();
extern uint32_t(__cdecl *gTSSimulatorClockAfterOverride)();
extern uint32_t(__cdecl *gTSSimulatorBudgetElapsedOverride)();
