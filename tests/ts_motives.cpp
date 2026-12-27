// Differential tests for cTSMotives (src/ts/cTSMotives.h/.cpp): standalone-shape 1-face class (vtable 0xdc4a8c,
// 18 slots), constructors/destructor/factory (0x436450, 0x436530, 0x4366a0, 0x436720), static curve-set initialiser
// (0x436970), all non-folded slots, and folded slots (0x148fb0, 0x1561d0, 0x231570, 0x436cf0) on our compiler vtable.
//
// Shared coverage note:
// - Original side objects are constructed by the original constructor/factory (0x436450, 0x436720) and called through
//   the original vtable (0xdc4a8c) or RVAs.
// - Our side objects are constructed by our C++ constructor/factory/adapters and every virtual slot is invoked through
//   our compiler-emitted vtable (CallSlot / cITSMotives *); only the vtable word at +0 is normalised via vtpair.
// - All overwritten image globals (0x10da800, 0x10da803, 0x10da808..0x10da91f, 0x10da92c, 0x10da938, 0x10cc288,
//   0x10c9378, 0x10faf94, 0x10cc45c) and code patches are restored via RAII on scope exit.
//
// Covered RVAs:
//   0x436450, 0x436530, 0x4366a0, 0x436720, 0x436830, 0x436890, 0x4368b0, 0x4368e0, 0x436900, 0x436970,
//   0x436c20, 0x436ca0, 0x436cd0, 0x436cf0, 0x436d30, 0x436d60, 0x436d90, 0x437380, 0x4373b0,
//   0x148fb0, 0x1561d0, 0x231570.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "game/game.h"
#include "ifaces/GscObjectDefTableStub.h"
#include "ifaces/SimServiceCStub.h"
#include "ifaces/BconTableStub.h"
#include "ifaces/cITSBehaviorConstantsStub.h"
#include "ifaces/cITSBehaviorStub.h"
#include "ifaces/cITSEnvironmentScoreManagerStub.h"
#include "ifaces/cITSMotiveCurveSetStub.h"
#include "ifaces/cITSMotiveCurveStub.h"
#include "ifaces/cITSObjectSelectorStub.h"
#include "ifaces/cITSPersonStub.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSMotives.h"
#include "ts/cTSMotiveCurveSet.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

uint32_t gTrapHits = 0;

template <typename Fn, typename... Args> auto CallSlot(void *obj, uint32_t slot, Args &&...args)
{
    void *const fnPtr = shape::VTableAt(obj, 0)[slot];
    return reinterpret_cast<Fn>(fnPtr)(obj, std::forward<Args>(args)...);
}

const void *MotivesOwnVTable()
{
    const uint8_t saved = cTSMotives::CurveSetsInitialized();
    cTSMotives::CurveSetsInitialized() = 1;
    alignas(cTSMotives) uint8_t storage[sizeof(cTSMotives)]{};
    cTSMotives *const obj = ::new (storage) cTSMotives();
    const void *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    obj->~cTSMotives();
    cTSMotives::CurveSetsInitialized() = saved;
    return vt;
}

const vtpair::Entry kMotivesVtPairs[] = {
    {"cTSMotives", cTSMotives::kVTable, &MotivesOwnVTable},
};
REGISTER_VT_PAIRS(kMotivesVtPairs);

constexpr uint32_t kFrameworkRva = 0x10c9378;
constexpr uint32_t kTSGlobalsRva = 0x10cc288;
constexpr uint32_t kSimServiceCRva = 0x10cc290;
constexpr uint32_t kOptionMaskRva = 0x10faf94;
constexpr uint32_t kCurveSetsInitRva = 0x10da800;
constexpr uint32_t kMoodCapsInitRva = 0x10da803;
constexpr uint32_t kCurveSetsRva = 0x10da808;
constexpr uint32_t kMoodCapValuesRva = 0x10da92c;
constexpr uint32_t kMoodCapThresholdsRva = 0x10da938;

template <typename T> struct SavedGlobal {
    T *mPtr;
    T mSaved;
    SavedGlobal(const OriginalImage &img, uint32_t rva, const T &value) : mPtr(img.At<T>(rva)), mSaved(*mPtr)
    {
        *mPtr = value;
    }
    explicit SavedGlobal(const OriginalImage &img, uint32_t rva) : mPtr(img.At<T>(rva)), mSaved(*mPtr) {}
    ~SavedGlobal() { *mPtr = mSaved; }
    SavedGlobal(const SavedGlobal &) = delete;
    SavedGlobal &operator=(const SavedGlobal &) = delete;
};

struct SavedBytes {
    uint8_t *mPtr;
    std::vector<uint8_t> mSaved;
    SavedBytes(const OriginalImage &img, uint32_t rva, size_t len)
        : mPtr(img.At<uint8_t>(rva)), mSaved(mPtr, mPtr + len)
    {
    }
    ~SavedBytes() { std::memcpy(mPtr, mSaved.data(), mSaved.size()); }
    SavedBytes(const SavedBytes &) = delete;
    SavedBytes &operator=(const SavedBytes &) = delete;
};

struct Event {
    std::string mTag;
    uint32_t mA = 0;
    uint32_t mB = 0;
    uint32_t mC = 0;
    std::string mText;
    bool operator==(const Event &o) const
    {
        return mTag == o.mTag && mA == o.mA && mB == o.mB && mC == o.mC && mText == o.mText;
    }
};

uint32_t FloatBits(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, 4);
    return bits;
}

std::vector<uint8_t> SnapshotMotives(const void *obj)
{
    std::vector<uint8_t> bytes(cTSMotives::kSize);
    std::memcpy(bytes.data(), obj, cTSMotives::kSize);
    vtpair::ToGameWords(bytes.data(), 4);
    return bytes;
}

class FakePerson : public ifaces::cITSPersonStub<FakePerson> {
public:
    uint32_t mId = 0;
    uint32_t mRefCount = 0;
    uint8_t mIsHuman = 1;
    int16_t mPersonData[256]{};
    std::vector<Event> *mLog = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    uint32_t AddRef() override
    {
        ++mRefCount;
        if (mLog) mLog->push_back({"person.AddRef", mId, mRefCount, 0, {}});
        return mRefCount;
    }
    uint32_t Release() override
    {
        --mRefCount;
        if (mLog) mLog->push_back({"person.Release", mId, mRefCount, 0, {}});
        return mRefCount;
    }
    uint16_t GetPersonData(uint32_t field, uint32_t flag) override
    {
        if (mLog) mLog->push_back({"person.GetData", mId, field, flag, {}});
        return (field < 256u) ? static_cast<uint16_t>(mPersonData[field]) : 0u;
    }
    uint8_t IsHuman() override
    {
        if (mLog) mLog->push_back({"person.IsHuman", mId, mIsHuman, 0, {}});
        return mIsHuman;
    }
};

class FakeEnvScoreManager : public ifaces::cITSEnvironmentScoreManagerStub<FakeEnvScoreManager> {
public:
    float mScore = 0.0f;
    std::vector<Event> *mLog = nullptr;
    void *mExpectedPerson = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    float GetEnvironmentScore(ifaces::cITSPerson *person) override
    {
        if (mLog) mLog->push_back({"env.GetScore", person == mExpectedPerson ? 1u : 0u, FloatBits(mScore), 0, {}});
        return mScore;
    }
};

class FakePiecewiseFn : public cITSMotivePiecewiseFunction {
public:
    uint32_t mSetId = 0;
    uint32_t mCurveId = 0;
    std::vector<Event> *mLog = nullptr;

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    void Reset(int32_t capacity) override
    {
        if (mLog) mLog->push_back({"fn.Reset", mSetId, mCurveId, static_cast<uint32_t>(capacity), {}});
    }
    void AddPoint(const MotiveCurvePoint *pt) override
    {
        if (mLog) mLog->push_back({"fn.AddPoint", mSetId, FloatBits(pt->mX), FloatBits(pt->mY), {}});
    }
};

class FakeCurve : public ifaces::cITSMotiveCurveStub<FakeCurve> {
public:
    uint32_t mSetId = 0;
    uint32_t mCurveId = 0;
    float mBaseWeight = 1.0f;
    float mSlope = 0.01f;
    FakePiecewiseFn mFn;
    std::vector<Event> *mLog = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    void *GetFunction() override
    {
        mFn.mSetId = mSetId;
        mFn.mCurveId = mCurveId;
        mFn.mLog = mLog;
        if (mLog) mLog->push_back({"curve.GetFn", mSetId, mCurveId, 0, {}});
        return &mFn;
    }
    void SetMotiveIndex(int32_t motive) override
    {
        if (mLog) mLog->push_back({"curve.SetIdx", mSetId, mCurveId, static_cast<uint32_t>(motive), {}});
    }
    float Evaluate(float x) override
    {
        const float w = mBaseWeight + mSlope * x;
        if (mLog) mLog->push_back({"curve.Eval", mSetId, mCurveId, FloatBits(x), {}});
        return w;
    }
};

// Sized to exactly 0x14 bytes so 14 instances fit contiguously into 0x10da808..0x10da91f!
struct FakeCurveSetState {
    uint32_t mSetId = 0;
    int32_t mCount = 16;
    FakeCurve mCurves[18];
    std::vector<Event> *mLog = nullptr;
};

class FakeCurveSetSlot : public ifaces::cITSMotiveCurveSetStub<FakeCurveSetSlot> {
public:
    FakeCurveSetState *mState = nullptr;
    uint32_t mPad[3]{};

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    void LoadFromStringTable(uint32_t groupId, uint32_t instanceId) override
    {
        if (mState && mState->mLog) {
            mState->mLog->push_back({"set.Load", mState->mSetId, groupId, instanceId, {}});
        }
    }
    int32_t GetCurveCount() override
    {
        return mState ? mState->mCount : 0;
    }
    ifaces::cITSMotiveCurve *GetCurveConst(int32_t index) override
    {
        return (mState && index >= 0 && index < 18) ? &mState->mCurves[index] : nullptr;
    }
    ifaces::cITSMotiveCurve *GetCurve(int32_t index) override
    {
        return (mState && index >= 0 && index < 18) ? &mState->mCurves[index] : nullptr;
    }
};
static_assert(sizeof(FakeCurveSetSlot) == kMotivesCurveSetSize, "FakeCurveSetSlot must fit 0x14-byte slot");

class FakeBehaviorConstants : public ifaces::cITSBehaviorConstantsStub<FakeBehaviorConstants> {
public:
    int16_t mValues[5]{};
    uint32_t mRefCount = 1;
    std::vector<Event> *mLog = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    uint32_t Release() override
    {
        --mRefCount;
        if (mLog) mLog->push_back({"bcon.Release", mRefCount, 0, 0, {}});
        return mRefCount;
    }
    int16_t GetConstant(uint32_t index) override
    {
        if (mLog) mLog->push_back({"bcon.GetConstant", index, 0, 0, {}});
        return (index < 5u) ? mValues[index] : 0;
    }
};

class FakeBehavior : public ifaces::cITSBehaviorStub<FakeBehavior> {
public:
    ifaces::cITSBehaviorConstants *mConstants = nullptr;
    std::vector<Event> *mLog = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    uint32_t GetConstants(uint32_t id, uint32_t iid, void *out) override
    {
        if (mLog) mLog->push_back({"beh.GetConstants", id, iid, mConstants ? 1u : 0u, {}});
        auto **pp = static_cast<ifaces::cITSBehaviorConstants **>(out);
        *pp = mConstants;
        return mConstants ? 1u : 0u;
    }
};

class FakeObjectSelector : public ifaces::cITSObjectSelectorStub<FakeObjectSelector> {
public:
    FakeBehavior *mBehavior = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    void *GetBehavior() override { return mBehavior; }
};

class FakeObjectDefTable : public ifaces::GscObjectDefTableStub<FakeObjectDefTable> {
public:
    FakeObjectSelector *mRecord = nullptr;
    std::vector<Event> *mLog = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    void *FindRecord(uint32_t packedId) override
    {
        if (mLog) mLog->push_back({"defTable.FindRecord", packedId, mRecord ? 1u : 0u, 0, {}});
        return mRecord;
    }
};

class FakeGlobalBconTable : public ifaces::BconTableStub<FakeGlobalBconTable> {
public:
    int32_t mCount = 5;
    int16_t mValues[5]{};

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    void vf2_BconTable() override {}
    int32_t GetCount() override { return mCount; }
    int16_t GetValue(uint32_t index) override { return (index < 5u) ? mValues[index] : 0; }
};

class FakeResourceService : public ifaces::SimServiceCStub<FakeResourceService> {
public:
    FakeGlobalBconTable *mTable = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    uint8_t GetResource(void *, uint32_t, void **out) override
    {
        *out = mTable;
        return mTable ? 1u : 0u;
    }
};

class FakeCmdLine : public cIGZCmdLine {
public:
    bool mHasDumpCurves = false;
    std::vector<Event> *mLog = nullptr;

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    int32_t ArgC() const override { std::abort(); }
    const char *ArgV(int32_t) const override { std::abort(); }
    bool GetCommandLineText(cIGZString &) const override { std::abort(); }
    int32_t Find(const cIGZString &, bool) const override { std::abort(); }
    int32_t FindSubString(const cIGZString &, bool) const override { std::abort(); }
    bool IsSwitchPresent(char, cIGZString &, bool) const override { std::abort(); }
    bool IsSwitchPresent(const cIGZString &sw) const override
    {
        if (mLog) mLog->push_back({"cmd.IsSwitch", mHasDumpCurves ? 1u : 0u, 0, 0, std::string(sw.Data(), sw.Strlen())});
        return mHasDumpCurves;
    }
    bool IsSwitchPresent(const cIGZString &, cIGZString &, bool) const override { std::abort(); }
    int32_t GetIndexOfSwitch(char, int32_t) const override { std::abort(); }
    int32_t GetIndexOfSwitch(const cIGZString &, int32_t) const override { std::abort(); }
    bool InsertArgument(const cIGZString &, int32_t) override { std::abort(); }
    bool EraseArgument(int32_t) override { std::abort(); }
};

class FakeFramework : public cIGZFrameWork {
public:
    FakeCmdLine *mCmdLine = nullptr;

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    bool AddSystemService(cIGZSystemService *) override { std::abort(); }
    bool RemoveSystemService(cIGZSystemService *) override { std::abort(); }
    bool GetSystemService(uint32_t, uint32_t, void **) override { std::abort(); }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override { std::abort(); }
    bool AddHook(cIGZFrameWorkHooks *) override { std::abort(); }
    bool RemoveHook(cIGZFrameWorkHooks *) override { std::abort(); }
    bool AddToTick(cIGZSystemService *) override { std::abort(); }
    bool RemoveFromTick(cIGZSystemService *) override { std::abort(); }
    bool AddToOnIdle(cIGZSystemService *) override { std::abort(); }
    bool RemoveFromOnIdle(cIGZSystemService *) override { std::abort(); }
    uint32_t GetOnIdleInterval() override { std::abort(); }
    void SetOnIdleInterval(int32_t) override { std::abort(); }
    void OnTick(uint32_t) override { std::abort(); }
    void OnIdle() override { std::abort(); }
    uint8_t IsTickEnabled() override { std::abort(); }
    void ToggleTick(uint32_t) override { std::abort(); }
    void Quit(int32_t) override { std::abort(); }
    void AbortiveQuit(int32_t) override { std::abort(); }
    cIGZCmdLine *CommandLine() override { return mCmdLine; }
    uint8_t IsInstall() override { std::abort(); }
    cIGZCOM *GetCOMObject() override { std::abort(); }
    uint32_t GetState() override { std::abort(); }
    void *GetDebugStream() override { std::abort(); }
    void *DefaultDebugStream() override { std::abort(); }
    void *DebugStream() override { std::abort(); }
    void SetDebugStream(void *) override { std::abort(); }
    bool SetDebugLevel(int32_t) override { std::abort(); }
    int32_t GetDebugLevel() override { std::abort(); }
    void *StdOut() override { std::abort(); }
    void *StdErr() override { std::abort(); }
    void *StdIn() override { std::abort(); }
    bool GetStream(uint32_t, uint32_t, void **) override { std::abort(); }
    bool SetStream(uint32_t, void *) override { std::abort(); }
    void SetApplication(cIGZApp *) override { std::abort(); }
    cIGZApp *Application() override { std::abort(); }
    void ReportException(const char *) override { std::abort(); }
    void *ExceptionNotificationObj() override { std::abort(); }
};

class FakeTSGlobals : public cITSGlobals {
public:
    FakeEnvScoreManager *mEnvMgr = nullptr;
    FakeObjectDefTable *mDefTable = nullptr;
    bool mTestingCheats = false;

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    void *GetSimulator() override { std::abort(); }
    cITSWantSimulator *GetWantFearService() override { std::abort(); }
    void *GetMemorySimulator() override { std::abort(); }
    cITSNeighborhood *GetNeighborhood() override { std::abort(); }
    void *GetUnidentified34() override { std::abort(); }
    ifaces::cITSNeighborhoodManager *GetNeighborhoodManager() override { std::abort(); }
    ifaces::cITSFamilyManager *GetFamilyManager() override { std::abort(); }
    ifaces::cITSNeighborManager *GetNeighborManager() override { std::abort(); }
    cITSNHoodTerrain *GetNeighborhoodTerrain() override { std::abort(); }
    void *GetOccupantManager() override { std::abort(); }
    void *GetLot() override { std::abort(); }
    void *GetLotCatalog() override { std::abort(); }
    void *GetUIBridge() override { std::abort(); }
    cITSCatalog *GetCatalog() override { std::abort(); }
    ifaces::cITSInventory *GetGlobalInventory() override { std::abort(); }
    void *GetRouteManager() override { std::abort(); }
    void *GetAttractionManager() override { std::abort(); }
    void *GetEnvironmentScoreManager() override { return mEnvMgr; }
    void *GetConfigurationManager() override { std::abort(); }
    void *GetConfigurationChangeManager() override { std::abort(); }
    ifaces::cITSGameStateController *GetGameStateController() override { std::abort(); }
    ifaces::GscObjectDefTable *GetObjectDefTable() override { return mDefTable; }
    cITSObjectTypeAttributeManager *GetObjectTypeAttributes() override { std::abort(); }
    ifaces::GscObjectTable *GetObjectTable() override { std::abort(); }
    void *GetGeneticsManager() override { std::abort(); }
    void *GetNeighborGeneticDataTable() override { std::abort(); }
    void *GetUnidentified84() override { std::abort(); }
    void *GetCameraEffectsSupport() override { std::abort(); }
    bool TestingCheatsEnabled() override { return mTestingCheats; }
    bool TextDebuggingEnabled() override { std::abort(); }
    void *GetWeatherInfo() override { std::abort(); }
    void *SetSimulator(void *) override { std::abort(); }
    void *SetWantFearService(void *) override { std::abort(); }
    void *SetMemorySimulator(void *) override { std::abort(); }
    void *SetNeighborhood(void *) override { std::abort(); }
    void *SetUnidentified34(void *) override { std::abort(); }
    void *SetNeighborhoodManager(void *) override { std::abort(); }
    void *SetNeighborhoodTerrain(void *) override { std::abort(); }
    void *SetUnidentified6C(void *) override { std::abort(); }
    void *SetFamilyManager(void *) override { std::abort(); }
    void *SetNeighborManager(void *) override { std::abort(); }
    void *SetLotCatalog(void *) override { std::abort(); }
    void *SetLot(void *) override { std::abort(); }
    void *SetGlobalInventory(void *) override { std::abort(); }
    void *SetRouteManager(void *) override { std::abort(); }
    void *SetAttractionManager(void *) override { std::abort(); }
    void *SetEnvironmentScoreManager(void *) override { std::abort(); }
    void *SetObjectDefTable(void *) override { std::abort(); }
    void *SetObjectTypeAttributes(void *) override { std::abort(); }
    void *SetObjectTable(void *) override { std::abort(); }
    void *SetNeighborGeneticDataTable(void *) override { std::abort(); }
    void *SetUnidentified84(void *) override { std::abort(); }
    void *SetCameraEffectsSupport(void *) override { std::abort(); }
    void SetTestingCheatsEnabled(uint32_t) override { std::abort(); }
    void SetTextDebuggingEnabled(bool) override { std::abort(); }
    void *SetWeatherInfo(void *) override { std::abort(); }
};

std::vector<Event> *gDumpLog = nullptr;
const uint8_t *gCurveSetBase = nullptr;

void __fastcall RecordDumpToFile(void *self, void *, const char *path)
{
    if (gDumpLog) {
        const uint32_t offset = static_cast<uint32_t>(static_cast<const uint8_t *>(self) - gCurveSetBase);
        gDumpLog->push_back({"dump", offset / kMotivesCurveSetSize, offset % kMotivesCurveSetSize, 0, path ? path : ""});
    }
}

void InstallFakeCurveSets(const OriginalImage &img, FakeCurveSetState (&states)[kMotivesCurveSetCount],
                          std::vector<Event> *log, int32_t count)
{
    auto *const table = img.At<uint8_t>(kCurveSetsRva);
    for (size_t s = 0; s < kMotivesCurveSetCount; ++s) {
        states[s].mSetId = static_cast<uint32_t>(s);
        states[s].mCount = count;
        states[s].mLog = log;
        for (int32_t c = 0; c < 18; ++c) {
            states[s].mCurves[c].mSetId = static_cast<uint32_t>(s);
            states[s].mCurves[c].mCurveId = static_cast<uint32_t>(c);
            // Distinct positive weights per (set, curve) so every age/species selection is uniquely observable.
            states[s].mCurves[c].mBaseWeight = 0.5f + 0.1f * static_cast<float>(s + 1) + 0.03f * static_cast<float>(c);
            states[s].mCurves[c].mSlope = 0.002f * static_cast<float>((c % 5) + 1);
            states[s].mCurves[c].mLog = log;
        }
        auto *const slot = ::new (table + s * kMotivesCurveSetSize) FakeCurveSetSlot();
        slot->mState = &states[s];
    }
}

std::vector<Event> *gVCallLog = nullptr;
void __fastcall FakeComputeMoodSlot(void *, void *)
{
    if (gVCallLog) gVCallLog->push_back({"self.ComputeMood", 0, 0, 0, {}});
}
void __fastcall FakeUpdateDisplayedMoodSlot(void *, void *)
{
    if (gVCallLog) gVCallLog->push_back({"self.UpdateDisplayedMood", 0, 0, 0, {}});
}
void __fastcall FakeSetPersonSlot(void *, void * /*edx*/, void *person)
{
    if (gVCallLog) gVCallLog->push_back({"self.SetPerson", person == nullptr ? 0u : 1u, 0, 0, {}});
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 1. Constructors, destructors, factory, and deleting destructor (0x436450, 0x436530, 0x4366a0, 0x436720)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(Motives_ConstructDestructCreate, 0x436450)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    using CreateFn = void *(__cdecl *)();

    auto origCtor = ctx.Original<CtorFn>(0x436450);
    auto origDtor = ctx.Original<DtorFn>(0x436530);
    auto origCreate = ctx.Original<CreateFn>(0x436720);

    SavedGlobal<uint8_t> initGuard(ctx.image, kCurveSetsInitRva, 1);

    // A) Construct & Destruct on random-seeded buffer (both null and non-null mPerson), plus adapter trap-vtable check.
    std::mt19937 rng(0x436450u);
    for (int trial = 0; trial < 4; ++trial) {
        alignas(cTSMotives) uint8_t origBuf[cTSMotives::kSize];
        alignas(cTSMotives) uint8_t oursBuf[cTSMotives::kSize];
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            origBuf[i] = static_cast<uint8_t>(rng());
        }
        std::memcpy(oursBuf, origBuf, sizeof(origBuf));

        origCtor(origBuf);
        cTSMotivesAdapters::Construct(oursBuf, nullptr);

        auto origSnap = SnapshotMotives(origBuf);
        auto oursSnap = SnapshotMotives(oursBuf);
        if (origSnap != oursSnap) {
            ctx.Fail("Construct state mismatch on trial %d", trial);
            return;
        }

        // Attach a fake person and destroy via Destruct adapter (with trap vtable on original-built object for trial 3).
        std::vector<Event> origLog, oursLog;
        FakePerson origP, oursP;
        origP.mId = oursP.mId = 7;
        origP.mRefCount = oursP.mRefCount = 3;
        origP.mLog = &origLog;
        oursP.mLog = &oursLog;

        if (trial >= 1) {
            auto *p1 = static_cast<ifaces::cITSPerson *>(&origP);
            auto *p2 = static_cast<ifaces::cITSPerson *>(&oursP);
            std::memcpy(origBuf + 0x88, &p1, 4);
            std::memcpy(oursBuf + 0x88, &p2, 4);
        }

        if (trial == 3) {
            // Trap vtable check: cTSMotivesAdapters::Destruct must not dispatch virtually through this->vt!
            gTrapHits = 0;
            void *trapVt[18];
            for (auto &slot : trapVt) slot = shape::TrapFor<shape::Count<gTrapHits>>(0);
            alignas(cTSMotives) uint8_t trapBuf[cTSMotives::kSize];
            std::memcpy(trapBuf, origBuf, sizeof(trapBuf));
            shape::VTableAt(trapBuf, 0) = trapVt;
            cTSMotivesAdapters::Destruct(reinterpret_cast<cTSMotives *>(trapBuf), nullptr);
            if (gTrapHits != 0) {
                ctx.Fail("cTSMotivesAdapters::Destruct dispatched virtually (%u hits)", gTrapHits);
                return;
            }
            origP.mRefCount = 3;
            origLog.clear();
        }

        origDtor(origBuf);
        cTSMotivesAdapters::Destruct(reinterpret_cast<cTSMotives *>(oursBuf), nullptr);

        if (origLog != oursLog) {
            ctx.Fail("Destruct event log mismatch on trial %d", trial);
            return;
        }
        auto origDtorSnap = SnapshotMotives(origBuf);
        auto oursDtorSnap = SnapshotMotives(oursBuf);
        if (origDtorSnap != oursDtorSnap) {
            ctx.Fail("Destruct final bytes mismatch on trial %d", trial);
            return;
        }
    }

    // B) Factory Create (0x436720) + Deleting Destructor (slot 17, 0x4366a0) with flags 0 and flags 1.
    {
        void *const origObj = origCreate();
        cTSMotives *const oursObj = cTSMotives::Create();
        if (!origObj || !oursObj) {
            ctx.Fail("Create returned null");
            return;
        }
        if (SnapshotMotives(origObj) != SnapshotMotives(oursObj)) {
            ctx.Fail("Create initial bytes mismatch");
            return;
        }

        // Destroy with flags 1 through vtable slot 17 and verify delete size == 0x8c.
        std::vector<Event> origLog, oursLog;
        FakePerson origP, oursP;
        origP.mId = oursP.mId = 11;
        origP.mRefCount = oursP.mRefCount = 2;
        origP.mLog = &origLog;
        oursP.mLog = &oursLog;

        auto *p1 = static_cast<ifaces::cITSPerson *>(&origP);
        auto *p2 = static_cast<ifaces::cITSPerson *>(&oursP);
        std::memcpy(static_cast<uint8_t *>(origObj) + 0x88, &p1, 4);
        oursObj->mPerson = p2;

        shape::DeleteRecorder delRec;
        delRec.Begin();
        CallSlot<DelDtorFn>(origObj, 17, 1u);
        delRec.End();
        const bool origDelOk = (delRec.Count() == 1 && delRec.Is(0, origObj, cTSMotives::kSize));
        delRec.Release();

        delRec.Begin();
        CallSlot<DelDtorFn>(oursObj, 17, 1u);
        delRec.End();
        const bool oursDelOk = (delRec.Count() == 1 && delRec.Is(0, oursObj, cTSMotives::kSize));
        delRec.Release();

        if (origLog != oursLog) {
            ctx.Fail("Deleting dtor (flags=1) log mismatch");
            return;
        }
        if (!origDelOk || !oursDelOk) {
            ctx.Fail("Deleting dtor (flags=1) delete record mismatch");
            return;
        }
    }

    // C) Deleting destructor flags = 0 (must not call operator delete).
    {
        alignas(cTSMotives) uint8_t origBuf[cTSMotives::kSize]{};
        alignas(cTSMotives) uint8_t oursBuf[cTSMotives::kSize]{};
        origCtor(origBuf);
        ::new (oursBuf) cTSMotives();

        shape::DeleteRecorder delRec;
        delRec.Begin();
        void *origRet = CallSlot<DelDtorFn>(origBuf, 17, 0u);
        delRec.End();
        const int origDelCount = delRec.Count();
        delRec.Release();

        delRec.Begin();
        void *oursRet = CallSlot<DelDtorFn>(oursBuf, 17, 0u);
        delRec.End();
        const int oursDelCount = delRec.Count();
        delRec.Release();

        if (origRet != origBuf || oursRet != oursBuf || origDelCount != 0 || oursDelCount != 0) {
            ctx.Fail("Deleting dtor (flags=0) mismatch");
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 2. All 18 vtable slots (0..17): QI, AddRef, Release, Reset, GetMotiveCount, IsMotiveValid, Get/SetPerson,
//    Get/SetMotive, Get/SetOldMotive, UpdateDisplayedMood, GetMotivePtr, GetOldMotivePtr
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(Motives_AllSlotsAndRefCount, 0x436ca0)
{
    using CtorFn = void *(__thiscall *)(void *);
    using QIFn = bool(__thiscall *)(void *, uint32_t, void **);
    using AddRefFn = uint32_t(__thiscall *)(void *);
    using ReleaseFn = uint32_t(__thiscall *)(void *);
    using ResetFn = void(__thiscall *)(void *);
    using CountFn = int32_t(__thiscall *)(void *);
    using ValidFn = bool(__thiscall *)(void *, uint32_t);
    using GetPersonFn = ifaces::cITSPerson *(__thiscall *)(void *);
    using SetPersonFn = void(__thiscall *)(void *, ifaces::cITSPerson *);
    using GetMotiveFn = float(__thiscall *)(void *, uint32_t);
    using SetMotiveFn = void(__thiscall *)(void *, uint32_t, float);
    using VoidFn = void(__thiscall *)(void *);
    using PtrFn = float *(__thiscall *)(void *, int32_t);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    auto origCtor = ctx.Original<CtorFn>(0x436450);
    SavedGlobal<uint8_t> initGuard(ctx.image, kCurveSetsInitRva, 1);

    alignas(cTSMotives) uint8_t origBuf[cTSMotives::kSize]{};
    alignas(cTSMotives) uint8_t oursBuf[cTSMotives::kSize]{};
    origCtor(origBuf);
    cTSMotives *const ours = ::new (oursBuf) cTSMotives();

    // Slot 0: QueryInterface (1, kIid, unknown)
    const uint32_t iids[] = {0x00000001u, cITSMotives::kIid, 0u, 0xdeadbeefu};
    for (uint32_t iid : iids) {
        void *origOut = reinterpret_cast<void *>(0x12345678u);
        void *oursOut = reinterpret_cast<void *>(0x12345678u);
        const bool r1 = CallSlot<QIFn>(origBuf, 0, iid, &origOut);
        const bool r2 = CallSlot<QIFn>(ours, 0, iid, &oursOut);
        if (r1 != r2) {
            ctx.Fail("QI(0x%x) bool mismatch: %d vs %d", iid, r1, r2);
            return;
        }
        const bool outMatch = r1 ? (origOut == origBuf && oursOut == ours)
                                 : (origOut == reinterpret_cast<void *>(0x12345678u) &&
                                    oursOut == reinterpret_cast<void *>(0x12345678u));
        if (!outMatch) {
            ctx.Fail("QI(0x%x) out mismatch", iid);
            return;
        }
    }

    // Slot 1 & 2: AddRef & Release.
    // The two successful QueryInterface calls above already incremented mRefCount from 0 to 2;
    // two more AddRefs drive mRefCount to 4, then three Releases decrement 4 -> 3 -> 2 -> 1 (never deleting stack buf).
    if (ours->mRefCount != 2u) {
        ctx.Fail("Expected mRefCount == 2 after 2 successful QI calls, got %u", ours->mRefCount);
        return;
    }
    for (int i = 0; i < 2; ++i) {
        const uint32_t a1 = CallSlot<AddRefFn>(origBuf, 1);
        const uint32_t a2 = CallSlot<AddRefFn>(ours, 1);
        if (a1 != a2) {
            ctx.Fail("AddRef mismatch: %u vs %u", a1, a2);
            return;
        }
    }
    if (ours->mRefCount != 4u) {
        ctx.Fail("Expected mRefCount == 4 before Releases, got %u", ours->mRefCount);
        return;
    }
    for (int i = 0; i < 3; ++i) {
        const uint32_t r1 = CallSlot<ReleaseFn>(origBuf, 2);
        const uint32_t r2 = CallSlot<ReleaseFn>(ours, 2);
        if (r1 != r2 || SnapshotMotives(origBuf) != SnapshotMotives(ours)) {
            ctx.Fail("Release step %d mismatch: %u vs %u", i, r1, r2);
            return;
        }
    }
    if (ours->mRefCount != 1u) {
        ctx.Fail("Expected mRefCount == 1 after 3 Releases, got %u", ours->mRefCount);
        return;
    }
    // Heap Release from refcount 1 and refcount 0
    for (uint32_t startRef : {0u, 1u}) {
        void *o1 = ctx.Original<void *(__cdecl *)()>(0x436720)();
        cTSMotives *o2 = cTSMotives::Create();
        if (startRef == 1u) {
            CallSlot<AddRefFn>(o1, 1);
            CallSlot<AddRefFn>(o2, 1);
        }
        shape::DeleteRecorder delRec;
        delRec.Begin();
        const uint32_t r1 = CallSlot<ReleaseFn>(o1, 2);
        delRec.End();
        const bool d1Ok = (delRec.Count() == 1 && delRec.Is(0, o1, cTSMotives::kSize));
        delRec.Release();

        delRec.Begin();
        const uint32_t r2 = CallSlot<ReleaseFn>(o2, 2);
        delRec.End();
        const bool d2Ok = (delRec.Count() == 1 && delRec.Is(0, o2, cTSMotives::kSize));
        delRec.Release();

        if (r1 != r2 || !d1Ok || !d2Ok) {
            ctx.Fail("Heap Release(startRef=%u) mismatch", startRef);
            return;
        }
    }

    // Slot 5: GetMotiveCount
    if (CallSlot<CountFn>(origBuf, 5) != CallSlot<CountFn>(ours, 5)) {
        ctx.Fail("GetMotiveCount mismatch");
        return;
    }

    // Slots 7 & 8: GetPerson & SetPerson (null -> p1 -> p1 -> p2 -> null)
    std::vector<Event> origLog, oursLog;
    FakePerson p1Orig, p1Ours, p2Orig, p2Ours;
    p1Orig.mId = p1Ours.mId = 1;
    p2Orig.mId = p2Ours.mId = 2;
    p1Orig.mRefCount = p1Ours.mRefCount = 5;
    p2Orig.mRefCount = p2Ours.mRefCount = 5;
    p1Orig.mLog = p2Orig.mLog = &origLog;
    p1Ours.mLog = p2Ours.mLog = &oursLog;

    auto checkSetPerson = [&](FakePerson *po, FakePerson *pu) -> bool {
        CallSlot<SetPersonFn>(origBuf, 8, po);
        CallSlot<SetPersonFn>(ours, 8, pu);
        if (origLog != oursLog) return false;
        if (CallSlot<GetPersonFn>(origBuf, 7) != po) return false;
        if (CallSlot<GetPersonFn>(ours, 7) != pu) return false;
        return true;
    };
    if (!checkSetPerson(&p1Orig, &p1Ours) || !checkSetPerson(&p1Orig, &p1Ours) || !checkSetPerson(&p2Orig, &p2Ours) ||
        !checkSetPerson(nullptr, nullptr)) {
        ctx.Fail("SetPerson/GetPerson sequence mismatch");
        return;
    }

    // Slot 6: IsMotiveValid (null person, human/pet, disabled mask 0x76 including negative sign-extended mask)
    const int16_t masks[] = {0, 0x0001, 0x0020, 0x4000, static_cast<int16_t>(0x8000), static_cast<int16_t>(0xffff)};
    for (uint32_t m = 0; m < 18; ++m) {
        const bool v1 = CallSlot<ValidFn>(origBuf, 6, m);
        const bool v2 = CallSlot<ValidFn>(ours, 6, m);
        if (v1 != v2) {
            ctx.Fail("IsMotiveValid(null, %u) mismatch: %d vs %d", m, v1, v2);
            return;
        }
    }
    CallSlot<SetPersonFn>(origBuf, 8, &p1Orig);
    CallSlot<SetPersonFn>(ours, 8, &p1Ours);
    for (uint8_t human : {uint8_t(0), uint8_t(1)}) {
        p1Orig.mIsHuman = p1Ours.mIsHuman = human;
        for (int16_t mask : masks) {
            p1Orig.mPersonData[0x76] = p1Ours.mPersonData[0x76] = mask;
            for (uint32_t m : {0u, 1u, 2u, 3u, 4u, 5u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 0xffffffffu}) {
                origLog.clear();
                oursLog.clear();
                const bool v1 = CallSlot<ValidFn>(origBuf, 6, m);
                const bool v2 = CallSlot<ValidFn>(ours, 6, m);
                if (v1 != v2 || origLog != oursLog) {
                    ctx.Fail("IsMotiveValid(human=%u, mask=0x%x, m=%u) mismatch", human, static_cast<uint16_t>(mask), m);
                    return;
                }
            }
        }
    }

    // Slots 9, 10, 11, 12: Get/SetMotive, Get/SetOldMotive (clamping, out of bounds, motive 13 override 0x79)
    const float testVals[] = {-150.0f, -100.0f, -42.5f, 0.0f, 37.25f, 100.0f, 250.0f};
    for (uint32_t m = 0; m < 18; ++m) {
        const float val = testVals[m % 7];
        CallSlot<SetMotiveFn>(origBuf, 11, m, val);
        CallSlot<SetMotiveFn>(ours, 11, m, val);
        CallSlot<SetMotiveFn>(origBuf, 12, m, -val);
        CallSlot<SetMotiveFn>(ours, 12, m, -val);
    }
    for (int16_t roomOverride : {int16_t(0), int16_t(75), int16_t(-60)}) {
        p1Orig.mPersonData[0x79] = p1Ours.mPersonData[0x79] = roomOverride;
        for (uint32_t m = 0; m < 18; ++m) {
            const float g1 = CallSlot<GetMotiveFn>(origBuf, 9, m);
            const float g2 = CallSlot<GetMotiveFn>(ours, 9, m);
            const float o1 = CallSlot<GetMotiveFn>(origBuf, 10, m);
            const float o2 = CallSlot<GetMotiveFn>(ours, 10, m);
            if (FloatBits(g1) != FloatBits(g2) || FloatBits(o1) != FloatBits(o2)) {
                ctx.Fail("GetMotive/GetOldMotive(m=%u, override=%d) mismatch", m, roomOverride);
                return;
            }
        }
    }
    // Motive 13 with null person
    CallSlot<SetPersonFn>(origBuf, 8, nullptr);
    CallSlot<SetPersonFn>(ours, 8, nullptr);
    if (FloatBits(CallSlot<GetMotiveFn>(origBuf, 9, 13u)) != FloatBits(CallSlot<GetMotiveFn>(ours, 9, 13u))) {
        ctx.Fail("GetMotive(13, null person) mismatch");
        return;
    }

    // Slot 14: UpdateDisplayedMood (clamps mMotives[3] -> mMotives[4])
    for (float mood : {-150.0f, -100.0f, -12.5f, 0.0f, 55.25f, 100.0f, 175.0f}) {
        std::memcpy(origBuf + 0x14, &mood, 4);
        ours->mMotives[3] = mood;
        CallSlot<VoidFn>(origBuf, 14);
        CallSlot<VoidFn>(ours, 14);
        if (SnapshotMotives(origBuf) != SnapshotMotives(ours)) {
            ctx.Fail("UpdateDisplayedMood(%.2f) mismatch", mood);
            return;
        }
    }

    // Slots 15 & 16: GetMotivePtr & GetOldMotivePtr
    for (int32_t idx : {-5, -1, 0, 1, 5, 12, 15, 16, 100}) {
        const ptrdiff_t d1 = reinterpret_cast<uint8_t *>(CallSlot<PtrFn>(origBuf, 15, idx)) - origBuf;
        const ptrdiff_t d2 = reinterpret_cast<uint8_t *>(CallSlot<PtrFn>(ours, 15, idx)) - oursBuf;
        const ptrdiff_t od1 = reinterpret_cast<uint8_t *>(CallSlot<PtrFn>(origBuf, 16, idx)) - origBuf;
        const ptrdiff_t od2 = reinterpret_cast<uint8_t *>(CallSlot<PtrFn>(ours, 16, idx)) - oursBuf;
        if (d1 != d2 || od1 != od2) {
            ctx.Fail("GetMotivePtr/GetOldMotivePtr(%d) offset mismatch", idx);
            return;
        }
    }

    // Slot 3: Reset (verifies virtual SetPerson(nullptr) + motive array reset)
    CallSlot<SetPersonFn>(origBuf, 8, &p1Orig);
    CallSlot<SetPersonFn>(ours, 8, &p1Ours);
    origLog.clear();
    oursLog.clear();
    CallSlot<ResetFn>(origBuf, 3);
    CallSlot<ResetFn>(ours, 3);
    if (origLog != oursLog || SnapshotMotives(origBuf) != SnapshotMotives(ours)) {
        ctx.Fail("Reset mismatch");
        return;
    }

    // Reset virtual dispatch check on slot 8 (SetPerson)
    {
        void *origVtCopy[18];
        void *oursVtCopy[18];
        std::memcpy(origVtCopy, shape::VTableAt(origBuf, 0), sizeof(origVtCopy));
        std::memcpy(oursVtCopy, shape::VTableAt(ours, 0), sizeof(oursVtCopy));
        origVtCopy[8] = reinterpret_cast<void *>(&FakeSetPersonSlot);
        oursVtCopy[8] = reinterpret_cast<void *>(&FakeSetPersonSlot);
        void **savedOrigVt = shape::VTableAt(origBuf, 0);
        void **savedOursVt = shape::VTableAt(ours, 0);
        shape::VTableAt(origBuf, 0) = origVtCopy;
        shape::VTableAt(ours, 0) = oursVtCopy;

        std::vector<Event> vOrig, vOurs;
        gVCallLog = &vOrig;
        CallSlot<ResetFn>(origBuf, 3);
        gVCallLog = &vOurs;
        CallSlot<ResetFn>(ours, 3);
        gVCallLog = nullptr;

        shape::VTableAt(origBuf, 0) = savedOrigVt;
        shape::VTableAt(ours, 0) = savedOursVt;
        if (vOrig != vOurs || vOrig.size() != 1) {
            ctx.Fail("Reset virtual SetPerson dispatch mismatch");
            return;
        }
    }

    CallSlot<DelDtorFn>(origBuf, 17, 0u);
    CallSlot<DelDtorFn>(ours, 17, 0u);
}

// ---------------------------------------------------------------------------------------------------------------------
// 3. cTSMotives::Update (0x436d90)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(Motives_Update, 0x436d90)
{
    using CtorFn = void *(__thiscall *)(void *);
    using SetPersonFn = void(__thiscall *)(void *, ifaces::cITSPerson *);
    using VoidFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    auto origCtor = ctx.Original<CtorFn>(0x436450);
    SavedGlobal<uint8_t> initGuard(ctx.image, kCurveSetsInitRva, 1);

    FakeTSGlobals globals;
    SavedGlobal<void *> globalsGuard(ctx.image, kTSGlobalsRva, &globals);

    std::mt19937 rng(0x436d90u);
    const int16_t reductionChoices[] = {-50, 0, 1, 25, 50, 75, 99, 100, 150};
    const int16_t deltaChoices[] = {-30000, -1000, -100, -1, 0, 1, 100, 1000, 30000};
    const uint32_t reductionFields[] = {0xe0u, 0xdfu, 0xddu, 0xe1u, 0xdbu, 0xdeu, 0xdcu};
    const uint32_t deltaFields[] = {0x65u, 0x61u, 0x5fu, 0x63u, 0x5du, 0x60u, 0x5eu, 0x64u, 0x6au};

    alignas(cTSMotives) uint8_t origBuf[cTSMotives::kSize]{};
    alignas(cTSMotives) uint8_t oursBuf[cTSMotives::kSize]{};
    origCtor(origBuf);
    cTSMotives *const ours = ::new (oursBuf) cTSMotives();

    // Patch slots 13 (ComputeMood) and 14 (UpdateDisplayedMood) on vtable copies to isolate Update and verify dispatch.
    void *origVtCopy[18];
    void *oursVtCopy[18];
    std::memcpy(origVtCopy, shape::VTableAt(origBuf, 0), sizeof(origVtCopy));
    std::memcpy(oursVtCopy, shape::VTableAt(ours, 0), sizeof(oursVtCopy));
    origVtCopy[13] = reinterpret_cast<void *>(&FakeComputeMoodSlot);
    oursVtCopy[13] = reinterpret_cast<void *>(&FakeComputeMoodSlot);
    origVtCopy[14] = reinterpret_cast<void *>(&FakeUpdateDisplayedMoodSlot);
    oursVtCopy[14] = reinterpret_cast<void *>(&FakeUpdateDisplayedMoodSlot);
    void **savedOrigVt = shape::VTableAt(origBuf, 0);
    void **savedOursVt = shape::VTableAt(ours, 0);

    FakePerson pOrig, pOurs;
    pOrig.mId = pOurs.mId = 1;
    pOrig.mRefCount = pOurs.mRefCount = 10;
    CallSlot<SetPersonFn>(origBuf, 8, &pOrig);
    CallSlot<SetPersonFn>(ours, 8, &pOurs);

    for (int trial = 0; trial < 32; ++trial) {
        std::vector<Event> origLog, oursLog;
        pOrig.mLog = &origLog;
        pOurs.mLog = &oursLog;

        for (uint32_t f : reductionFields) {
            const int16_t v = reductionChoices[rng() % 9];
            pOrig.mPersonData[f] = pOurs.mPersonData[f] = v;
        }
        for (uint32_t f : deltaFields) {
            const int16_t v = deltaChoices[rng() % 9];
            pOrig.mPersonData[f] = pOurs.mPersonData[f] = v;
        }

        // Seed starting motive values (including near +/-100 clamp boundaries)
        for (uint32_t i = 0; i < 16; ++i) {
            const float startVal = (trial == 0) ? -120.0f
                                   : (trial == 1)
                                       ? 120.0f
                                       : static_cast<float>(static_cast<int32_t>(rng() % 240) - 120) * 0.9f;
            std::memcpy(origBuf + 8 + i * 4, &startVal, 4);
            ours->mMotives[i] = startVal;
        }

        FakeEnvScoreManager envOrig, envOurs;
        envOrig.mScore = envOurs.mScore = static_cast<float>(static_cast<int32_t>(rng() % 240) - 120);
        envOrig.mLog = &origLog;
        envOurs.mLog = &oursLog;
        envOrig.mExpectedPerson = &pOrig;
        envOurs.mExpectedPerson = &pOurs;

        const bool hasEnv = (trial % 3 != 0);
        shape::VTableAt(origBuf, 0) = origVtCopy;
        shape::VTableAt(ours, 0) = oursVtCopy;

        globals.mEnvMgr = hasEnv ? &envOrig : nullptr;
        gVCallLog = &origLog;
        CallSlot<VoidFn>(origBuf, 4);

        globals.mEnvMgr = hasEnv ? &envOurs : nullptr;
        gVCallLog = &oursLog;
        CallSlot<VoidFn>(ours, 4);
        gVCallLog = nullptr;

        shape::VTableAt(origBuf, 0) = savedOrigVt;
        shape::VTableAt(ours, 0) = savedOursVt;

        if (origLog != oursLog) {
            ctx.Fail("Update trial %d event log mismatch (orig=%zu ours=%zu)", trial, origLog.size(), oursLog.size());
            return;
        }
        // Compare motives & oldMotives (skip mPerson pointer address at +0x88)
        if (std::memcmp(origBuf + 8, oursBuf + 8, 0x80) != 0) {
            ctx.Fail("Update trial %d motive arrays mismatch", trial);
            return;
        }
    }

    pOrig.mLog = pOurs.mLog = nullptr;
    CallSlot<DelDtorFn>(origBuf, 17, 0u);
    CallSlot<DelDtorFn>(ours, 17, 0u);
}

// ---------------------------------------------------------------------------------------------------------------------
// 4. cTSMotives::ComputeMood (0x4373b0) — all 14 age/species curve sets, disabled mask, bonus, option 0x80 BCON caps
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(Motives_ComputeMood, 0x4373b0)
{
    using CtorFn = void *(__thiscall *)(void *);
    using SetPersonFn = void(__thiscall *)(void *, ifaces::cITSPerson *);
    using VoidFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    auto origCtor = ctx.Original<CtorFn>(0x436450);

    SavedGlobal<uint8_t> initGuard(ctx.image, kCurveSetsInitRva, 1);
    SavedGlobal<uint8_t> capInitGuard(ctx.image, kMoodCapsInitRva, 0);
    SavedBytes curveSetsBackup(ctx.image, kCurveSetsRva, kMotivesCurveSetCount * kMotivesCurveSetSize);
    SavedBytes capValsBackup(ctx.image, kMoodCapValuesRva, kMotivesMoodCapCount * sizeof(int16_t));
    SavedBytes capThreshBackup(ctx.image, kMoodCapThresholdsRva, kMotivesMoodCapCount * sizeof(int16_t));
    SavedGlobal<uint32_t> optMaskGuard(ctx.image, kOptionMaskRva, 0x1000u); // option 0x80 OFF initially

    FakeTSGlobals globals;
    SavedGlobal<void *> globalsGuard(ctx.image, kTSGlobalsRva, &globals);

    FakeResourceService resSvc;
    SavedGlobal<void *> resSvcGuard(ctx.image, kSimServiceCRva, &resSvc);

    alignas(cTSMotives) uint8_t origBuf[cTSMotives::kSize]{};
    alignas(cTSMotives) uint8_t oursBuf[cTSMotives::kSize]{};
    origCtor(origBuf);
    cTSMotives *const ours = ::new (oursBuf) cTSMotives();

    // Seed varied motive values
    for (uint32_t i = 0; i < 16; ++i) {
        const float v = -80.0f + 11.5f * static_cast<float>(i);
        std::memcpy(origBuf + 8 + i * 4, &v, 4);
        ours->mMotives[i] = v;
    }

    FakeCurveSetState states[kMotivesCurveSetCount];

    // A) Every species/age branch (plus null person, zero-curve count, zero-weight, disabledMask, moodBonus overflow).
    struct AgeCase {
        bool hasPerson;
        int16_t species;
        int16_t age;
        int16_t disabledMask;
        int16_t bonus;
        int32_t curveCount;
    };
    const AgeCase cases[] = {
        {false, 0, 0, 0, 0, 16},
        {true, 0, 0, 0, 0, 16},    // Human baby (age <= 1) -> set 13
        {true, 0, 1, 0, 5, 16},    // Human baby boundary
        {true, 0, 2, 0, -5, 16},   // Human toddler -> set 2
        {true, 0, 3, 0, 0, 16},    // Human child -> set 1
        {true, 0, 15, 0, 0, 16},   // Human child upper boundary
        {true, 0, 16, 0, 0, 16},   // Human teen -> set 3
        {true, 0, 18, 0, 0, 16},   // Human teen upper boundary
        {true, 0, 19, 0, 0, 16},   // Human adult -> set 0
        {true, 0, 50, 0, 0, 16},   // Human adult upper boundary
        {true, 0, 51, 0, 0, 16},   // Human elder -> set 4
        {true, 1, 18, 0, 0, 16},   // Large dog puppy -> set 11
        {true, 1, 19, 0, 0, 16},   // Large dog adult -> set 5
        {true, 1, 50, 0, 0, 16},   // Large dog adult upper
        {true, 1, 51, 0, 0, 16},   // Large dog elder -> set 6
        {true, 2, 18, 0, 0, 16},   // Small dog puppy -> set 11
        {true, 2, 19, 0, 0, 16},   // Small dog adult -> set 7
        {true, 2, 51, 0, 0, 16},   // Small dog elder -> set 8
        {true, 3, 18, 0, 0, 16},   // Cat kitten -> set 12
        {true, 3, 19, 0, 0, 16},   // Cat adult -> set 9
        {true, 3, 51, 0, 0, 16},   // Cat elder -> set 10
        {true, 4, 25, 0, 0, 16},   // Unknown species -> default set 0
        {true, -1, 25, 0, 0, 16},  // Negative species -> default set 0
        {true, 0, 25, 0x00a5, 10, 16},   // Disabled mask bits
        {true, 0, 25, static_cast<int16_t>(0xffff), 20, 16}, // All disabled -> totalWeight == 0
        {true, 0, 25, 0, 200, 16},       // Clamp > +100
        {true, 0, 25, 0, -250, 16},      // Clamp < -100
        {true, 0, 25, 0, 0, 0},          // curveCount == 0
        {true, 0, 25, 0, 0, 18},         // curveCount > 16 (skips >= 16)
    };

    FakePerson pOrig, pOurs;
    pOrig.mId = pOurs.mId = 3;
    pOrig.mRefCount = pOurs.mRefCount = 50;

    for (size_t idx = 0; idx < sizeof(cases) / sizeof(cases[0]); ++idx) {
        const AgeCase &c = cases[idx];
        std::vector<Event> origLog, oursLog;
        pOrig.mLog = nullptr;
        pOurs.mLog = nullptr;
        CallSlot<SetPersonFn>(origBuf, 8, c.hasPerson ? &pOrig : nullptr);
        CallSlot<SetPersonFn>(ours, 8, c.hasPerson ? &pOurs : nullptr);
        pOrig.mPersonData[0xba] = pOurs.mPersonData[0xba] = c.species;
        pOrig.mPersonData[0x3a] = pOurs.mPersonData[0x3a] = c.age;
        pOrig.mPersonData[0x76] = pOurs.mPersonData[0x76] = c.disabledMask;
        pOrig.mPersonData[0xa3] = pOurs.mPersonData[0xa3] = c.bonus;

        InstallFakeCurveSets(ctx.image, states, &origLog, c.curveCount);
        pOrig.mLog = &origLog;
        CallSlot<VoidFn>(origBuf, 13);

        InstallFakeCurveSets(ctx.image, states, &oursLog, c.curveCount);
        pOurs.mLog = &oursLog;
        CallSlot<VoidFn>(ours, 13);

        if (origLog != oursLog || std::memcmp(origBuf + 8, oursBuf + 8, 0x80) != 0) {
            ctx.Fail("ComputeMood case %zu (species=%d age=%d) mismatch", idx, c.species, c.age);
            return;
        }
    }

    // B) Option 0x80 mood cap paths:
    //    (1) FindRecord == nullptr -> sets init flag, no crash
    //    (2) FindRecord != nullptr, GetConstants == nullptr
    //    (3) FindRecord != nullptr, GetConstants != nullptr -> loads 5 caps & 5 thresholds, caps mood by PersonData 0x14
    *ctx.image.At<uint32_t>(kOptionMaskRva) = 0x1080u; // bit 0x80 ON!

    FakeObjectDefTable defTable;
    FakeObjectSelector selector;
    FakeBehavior behavior;
    FakeBehaviorConstants bcon;
    FakeGlobalBconTable globalBcon;
    globals.mDefTable = &defTable;
    selector.mBehavior = &behavior;
    resSvc.mTable = &globalBcon;

    const int16_t caps[5] = {80, 60, 40, 20, -10};
    const int16_t thresh[5] = {500, 300, 150, 50, 0};
    for (int i = 0; i < 5; ++i) {
        bcon.mValues[i] = caps[i];
        globalBcon.mValues[i] = thresh[i];
    }

    pOrig.mLog = pOurs.mLog = nullptr;
    CallSlot<SetPersonFn>(origBuf, 8, &pOrig);
    CallSlot<SetPersonFn>(ours, 8, &pOurs);
    pOrig.mPersonData[0xba] = pOurs.mPersonData[0xba] = 0;
    pOrig.mPersonData[0x3a] = pOurs.mPersonData[0x3a] = 25;
    pOrig.mPersonData[0x76] = pOurs.mPersonData[0x76] = 0;
    pOrig.mPersonData[0xa3] = pOurs.mPersonData[0xa3] = 90; // push mood high so cap triggers

    for (int sub = 0; sub < 3; ++sub) {
        defTable.mRecord = (sub == 0) ? nullptr : &selector;
        behavior.mConstants = (sub == 2) ? &bcon : nullptr;

        std::vector<Event> origLog, oursLog;
        defTable.mLog = &origLog;
        behavior.mLog = &origLog;
        bcon.mLog = &origLog;
        bcon.mRefCount = 1;
        *ctx.image.At<uint8_t>(kMoodCapsInitRva) = 0;
        std::memset(ctx.image.At<uint8_t>(kMoodCapValuesRva), 0, 10);
        std::memset(ctx.image.At<uint8_t>(kMoodCapThresholdsRva), 0, 10);
        pOrig.mPersonData[0x14] = 200;
        InstallFakeCurveSets(ctx.image, states, &origLog, 16);
        pOrig.mLog = &origLog;
        CallSlot<VoidFn>(origBuf, 13);
        const uint8_t origFlag = *ctx.image.At<uint8_t>(kMoodCapsInitRva);
        int16_t origCapsOut[5], origThreshOut[5];
        std::memcpy(origCapsOut, ctx.image.At<void>(kMoodCapValuesRva), 10);
        std::memcpy(origThreshOut, ctx.image.At<void>(kMoodCapThresholdsRva), 10);

        defTable.mLog = &oursLog;
        behavior.mLog = &oursLog;
        bcon.mLog = &oursLog;
        bcon.mRefCount = 1;
        *ctx.image.At<uint8_t>(kMoodCapsInitRva) = 0;
        std::memset(ctx.image.At<uint8_t>(kMoodCapValuesRva), 0, 10);
        std::memset(ctx.image.At<uint8_t>(kMoodCapThresholdsRva), 0, 10);
        pOurs.mPersonData[0x14] = 200;
        InstallFakeCurveSets(ctx.image, states, &oursLog, 16);
        pOurs.mLog = &oursLog;
        CallSlot<VoidFn>(ours, 13);
        const uint8_t oursFlag = *ctx.image.At<uint8_t>(kMoodCapsInitRva);
        int16_t oursCapsOut[5], oursThreshOut[5];
        std::memcpy(oursCapsOut, ctx.image.At<void>(kMoodCapValuesRva), 10);
        std::memcpy(oursThreshOut, ctx.image.At<void>(kMoodCapThresholdsRva), 10);

        if (origLog != oursLog || origFlag != oursFlag || std::memcmp(origCapsOut, oursCapsOut, 10) != 0 ||
            std::memcmp(origThreshOut, oursThreshOut, 10) != 0 ||
            std::memcmp(origBuf + 8, oursBuf + 8, 0x80) != 0) {
            ctx.Fail("ComputeMood option-0x80 init sub=%d mismatch", sub);
            return;
        }
    }

    // Cached option-0x80 cap checks across all 5 thresholds + below all + below cap + null person
    for (int16_t metric : {int16_t(600), int16_t(300), int16_t(150), int16_t(50), int16_t(0), int16_t(-5)}) {
        for (int16_t bonus : {int16_t(90), int16_t(-90)}) {
            pOrig.mPersonData[0x14] = pOurs.mPersonData[0x14] = metric;
            pOrig.mPersonData[0xa3] = pOurs.mPersonData[0xa3] = bonus;
            pOrig.mLog = pOurs.mLog = nullptr;
            InstallFakeCurveSets(ctx.image, states, nullptr, 16);
            CallSlot<VoidFn>(origBuf, 13);
            CallSlot<VoidFn>(ours, 13);
            if (std::memcmp(origBuf + 8, oursBuf + 8, 0x80) != 0) {
                ctx.Fail("ComputeMood cached cap metric=%d bonus=%d mismatch", metric, bonus);
                return;
            }
        }
    }
    // Option-0x80 with null person
    CallSlot<SetPersonFn>(origBuf, 8, nullptr);
    CallSlot<SetPersonFn>(ours, 8, nullptr);
    CallSlot<VoidFn>(origBuf, 13);
    CallSlot<VoidFn>(ours, 13);
    if (std::memcmp(origBuf + 8, oursBuf + 8, 0x80) != 0) {
        ctx.Fail("ComputeMood option-0x80 null person mismatch");
        return;
    }

    CallSlot<DelDtorFn>(origBuf, 17, 0u);
    CallSlot<DelDtorFn>(ours, 17, 0u);
}

// ---------------------------------------------------------------------------------------------------------------------
// 5. cTSMotives::InitMoodWeightCurveSets (0x436970)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(Motives_InitMoodWeightCurveSets, 0x436970)
{
    using InitFn = void(__cdecl *)();
    auto origInit = ctx.Original<InitFn>(0x436970);

    SavedGlobal<uint8_t> initGuard(ctx.image, kCurveSetsInitRva, 0);
    SavedBytes curveSetsBackup(ctx.image, kCurveSetsRva, kMotivesCurveSetCount * kMotivesCurveSetSize);

    FakeCmdLine cmdLine;
    FakeFramework framework;
    framework.mCmdLine = &cmdLine;
    FakeTSGlobals globals;

    SavedGlobal<void *> fwGuard(ctx.image, kFrameworkRva, &framework);
    SavedGlobal<void *> globalsGuard(ctx.image, kTSGlobalsRva, &globals);

    // Patch 0x47e8a0 and our cTSMotiveCurveSet::DumpToFile so dumpCurves mode logs cleanly without touching disk!
    cTSMotiveCurveSet dummyCurveSet;
    shape::StandIn dumpStand(0x47e8a0,
                             shape::VirtualMemberCode(&cTSMotiveCurveSet::DumpToFile, shape::VTableAt(&dummyCurveSet, 0)),
                             &RecordDumpToFile);
    gCurveSetBase = ctx.image.At<uint8_t>(kCurveSetsRva);

    FakeCurveSetState states[kMotivesCurveSetCount];

    struct InitCase {
        uint8_t initialFlag;
        int32_t curveCount;
        bool cheats;
        bool dumpSwitch;
    };
    const InitCase cases[] = {
        {1, 16, false, false}, // already initialised -> no-op
        {0, 0, false, false},  // count == 0, cheats off
        {0, 2, false, false},  // count == 2, cheats off
        {0, 2, true, false},   // cheats on, switch absent
        {0, 2, true, true},    // cheats on, dumpCurves present -> logs all 14 dump paths
    };

    for (size_t idx = 0; idx < sizeof(cases) / sizeof(cases[0]); ++idx) {
        const InitCase &c = cases[idx];
        std::vector<Event> origLog, oursLog;

        globals.mTestingCheats = c.cheats;
        cmdLine.mHasDumpCurves = c.dumpSwitch;

        *ctx.image.At<uint8_t>(kCurveSetsInitRva) = c.initialFlag;
        InstallFakeCurveSets(ctx.image, states, &origLog, c.curveCount);
        cmdLine.mLog = &origLog;
        gDumpLog = &origLog;
        origInit();
        const uint8_t origFlag = *ctx.image.At<uint8_t>(kCurveSetsInitRva);

        *ctx.image.At<uint8_t>(kCurveSetsInitRva) = c.initialFlag;
        InstallFakeCurveSets(ctx.image, states, &oursLog, c.curveCount);
        cmdLine.mLog = &oursLog;
        gDumpLog = &oursLog;
        cTSMotives::InitMoodWeightCurveSets();
        const uint8_t oursFlag = *ctx.image.At<uint8_t>(kCurveSetsInitRva);

        gDumpLog = nullptr;
        cmdLine.mLog = nullptr;

        if (origLog != oursLog || origFlag != oursFlag) {
            ctx.Fail("InitMoodWeightCurveSets case %zu mismatch (orig=%zu ours=%zu flag=%u/%u)", idx, origLog.size(),
                     oursLog.size(), origFlag, oursFlag);
            return;
        }
    }

    // Also verify ctor (0x436450) and Reset (0x436900) invoke InitMoodWeightCurveSets when flag == 0.
    {
        using CtorFn = void *(__thiscall *)(void *);
        using ResetFn = void(__thiscall *)(void *);
        using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
        auto origCtor = ctx.Original<CtorFn>(0x436450);

        globals.mTestingCheats = false;
        std::vector<Event> origLog, oursLog;

        alignas(cTSMotives) uint8_t origBuf[cTSMotives::kSize]{};
        alignas(cTSMotives) uint8_t oursBuf[cTSMotives::kSize]{};

        *ctx.image.At<uint8_t>(kCurveSetsInitRva) = 0;
        InstallFakeCurveSets(ctx.image, states, &origLog, 1);
        origCtor(origBuf);
        *ctx.image.At<uint8_t>(kCurveSetsInitRva) = 0;
        CallSlot<ResetFn>(origBuf, 3);
        CallSlot<DelDtorFn>(origBuf, 17, 0u);

        *ctx.image.At<uint8_t>(kCurveSetsInitRva) = 0;
        InstallFakeCurveSets(ctx.image, states, &oursLog, 1);
        cTSMotives *const ours = ::new (oursBuf) cTSMotives();
        *ctx.image.At<uint8_t>(kCurveSetsInitRva) = 0;
        CallSlot<ResetFn>(ours, 3);
        CallSlot<DelDtorFn>(ours, 17, 0u);

        if (origLog != oursLog || origLog.empty()) {
            ctx.Fail("Ctor/Reset lazy InitMoodWeightCurveSets mismatch");
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// GetSimAgeName (0x54ae80): every age, and the numbers either side of the range (the original compares unsigned).
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(Motives_GetSimAgeName, 0x54ae80)
{
    const auto original = ctx.Original<const char *(__cdecl *)(int32_t)>(0x54ae80);
    const auto compare = [&](int32_t age) {
        const char *const want = original(age);
        const char *const got = GetSimAgeName(age);
        ++ctx.cases;
        if (std::strcmp(want, got) != 0) ctx.Fail("age %d: original \"%s\", ours \"%s\"", age, want, got);
    };
    for (int32_t age = -4; age <= 40; ++age) compare(age);
    for (const int32_t age : {INT32_MIN, INT32_MIN + 5, INT32_MAX, 0x10000, 0x10005, 0x100}) compare(age);
}
