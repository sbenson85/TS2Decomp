// Differential tests for cTSPerson slice 7 (lane 261221k, src/ts/cTSPersonSlice7.cpp):
//   - 0x5266e0 ActionMotiveSnapshot::ActionMotiveSnapshot (ConstructActionMotiveSnapshot)
//   - 0x526930 ActionStatsRecord::~ActionStatsRecord (DestructActionStatsRecord)
//   - 0x526c90 ActionStatsTracker::FindOrCreatePersonState
//   - 0x5275c0 ActionStatsTracker::RecordPersonAction
//   - 0x523970 cTSPerson::UpdateMoodFromInventory
//   - 0x51e320 cTSPerson::OnRunFinished (slot 343)
//
// Narrowing (docs/verification.md):
//   - 0x5266e0: when person != null, GetSimObject(), GetObjectInfo(), and GetMotives() are non-null (unchecked in original).
//   - 0x526c90: when appending a new PersonActionState, person, GetSimObject(), GetObjectInfo(), and GetPersonDataTable()
//     are non-null (unchecked in original). Unwritten padding/uninitialised fields in the original (mPad06, mPad0E,
//     mSample.mSnapshot.mUnidentified28, mSample.mSimTimeMinutes, mSample.mBranchFlag, mSample.mPad, mPad232; 0x526d0c..0x526dc1)
//     are not compared byte-for-byte against our value-initialised zeroes.
//   - 0x5275c0: when mEnabled != 0, person, GetCurrentInteraction(), GetPreviousInteraction() (for guid != 0),
//     GetTreeSim() (when no routing aggregate), TSGlobals(), GetSimulator(), and GetObjectDefTable() are non-null
//     (unchecked in original). Unwritten ActionMotiveSnapshot::mUnidentified28 (+0x28) and ActionStatsSample::mPad (+0x4d..+0x4f)
//     are not compared (never written by 0x5266e0, 0x526c90, or 0x5275c0).
//   - 0x523970: UpdateMoodFromEntries (0x5200d0) is stood in on both sides so all int16_t mood token properties (including
//     zero scores and -500 bonuses) are tested without triggering 0x5200d0's 0/0 NaN narrowing. When sendMessage is true and
//     GetCachedMessageServer() is non-null, GetSimObject() and GetObjectInfo() are non-null (unchecked in original).
//   - 0x51e320: UpdateMoodFromInventory (0x523970), TickTargetCooldown (0x55d360), and RecordPersonAction (0x5275c0) are
//     stood in on both sides so OnRunFinished is verified in isolation; mMotives and mLearnedBehaviors are non-null when
//     reached (unchecked in original).
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "ts_services_fixture.h"

#include "gz/cIGZString.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/cTSInteraction.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSLearnedBehavior.h"
#include "ifaces/cITSMotives.h"
#include "ts/cTSPerson.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "ts/cTSSimulator.h"

#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }
template <typename T, size_t N> T PickOf(std::mt19937 &rng, const T (&values)[N])
{
    return values[Pick(rng, static_cast<uint32_t>(N))];
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }

// RAII snapshot/restore for raw image globals (e.g. ActionStatsTracker at 0x10dacc0).
template <size_t N> struct ImageBytesScope {
    uint8_t *addr;
    uint8_t saved[N];
    explicit ImageBytesScope(uint32_t rva) : addr(GameAddress<uint8_t>(rva))
    {
        std::memcpy(saved, addr, N);
        std::memset(addr, 0, N);
    }
    ~ImageBytesScope() { std::memcpy(addr, saved, N); }
    ImageBytesScope(const ImageBytesScope &) = delete;
    ImageBytesScope &operator=(const ImageBytesScope &) = delete;
};

struct CellScope {
    void **cell;
    void *saved;
    explicit CellScope(uint32_t rva, void *value = nullptr) : cell(GameAddress<void *>(rva)), saved(*cell)
    {
        *cell = value;
    }
    ~CellScope() { *cell = saved; }
    CellScope(const CellScope &) = delete;
    CellScope &operator=(const CellScope &) = delete;
};

// ============================================================================
// 1. ActionMotiveSnapshot::ActionMotiveSnapshot (0x5266e0)
// ============================================================================

struct SnapState {
    std::vector<uint32_t> trace;
    uint32_t simGuid = 0;
    uint32_t personDataA0 = 0;
    float motives[16] = {};
    void *personVt[32] = {};
    void *simObjVt[64] = {};
    void *objInfoVt[32] = {};
    void *motivesVt[18] = {};
    struct Box {
        void **vt;
    };
    Box personBox{personVt};
    Box simObjBox{simObjVt};
    Box objInfoBox{objInfoVt};
    Box motivesBox{motivesVt};
};

SnapState *gSnap = nullptr;

void *__fastcall SnapGetSimObject(void *, void *) { difftest::NotCounted nc; gSnap->trace.push_back(0x1008u); return &gSnap->simObjBox; }
uint32_t __fastcall SnapGetPersonData(void *, void *, uint32_t field, uint32_t flag) { difftest::NotCounted nc; gSnap->trace.push_back(0x100au); gSnap->trace.push_back(field); gSnap->trace.push_back(flag); return gSnap->personDataA0; }
void *__fastcall SnapGetMotives(void *, void *) { difftest::NotCounted nc; gSnap->trace.push_back(0x1011u); return &gSnap->motivesBox; }
void *__fastcall SnapGetObjectInfo(void *, void *) { difftest::NotCounted nc; gSnap->trace.push_back(0x203du); return &gSnap->objInfoBox; }
uint32_t __fastcall SnapGetDataId(void *, void *) { difftest::NotCounted nc; gSnap->trace.push_back(0x301cu); return gSnap->simGuid; }
float __fastcall SnapGetMotive(void *, void *, uint32_t index) { difftest::NotCounted nc; gSnap->trace.push_back(0x4009u); gSnap->trace.push_back(index); return index < 16 ? gSnap->motives[index] : 0.0f; }

void WireSnapState(SnapState &s)
{
    s.personVt[8] = reinterpret_cast<void *>(&SnapGetSimObject);
    s.personVt[10] = reinterpret_cast<void *>(&SnapGetPersonData);
    s.personVt[17] = reinterpret_cast<void *>(&SnapGetMotives);
    s.simObjVt[61] = reinterpret_cast<void *>(&SnapGetObjectInfo);
    s.objInfoVt[28] = reinterpret_cast<void *>(&SnapGetDataId);
    s.motivesVt[9] = reinterpret_cast<void *>(&SnapGetMotive);
}

DIFF_TEST(TSPerson7_ConstructActionMotiveSnapshot, 0x5266e0)
{
    const auto orig = ctx.Original<ActionMotiveSnapshot *(__thiscall *)(void *, void *)>(0x5266e0);
    static constexpr uint16_t kSpecialWords[] = {0, 1, 0x7fff, 0x8000, 0xffff, 0x1234, 0xfffe};

    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed ^ 0x5266e0u);
        const bool isNull = seed < 20 ? (seed % 2 == 0) : Chance(rng, 4);

        SnapState stA, stB;
        WireSnapState(stA);
        WireSnapState(stB);
        stA.simGuid = stB.simGuid = rng();
        const uint16_t rawWord = Chance(rng, 2) ? PickOf(rng, kSpecialWords) : static_cast<uint16_t>(rng());
        stA.personDataA0 = stB.personDataA0 = (rng() & 0xffff0000u) | rawWord;
        for (uint32_t m = 0; m < 16; ++m) {
            const float val = static_cast<float>(static_cast<int32_t>(Pick(rng, 2001)) - 1000) * 0.25f +
                              static_cast<float>(m) * 13.5f;
            stA.motives[m] = stB.motives[m] = val;
        }
        stA.trace.reserve(64);
        stB.trace.reserve(64);

        alignas(ActionMotiveSnapshot) uint8_t bufA[sizeof(ActionMotiveSnapshot)];
        alignas(ActionMotiveSnapshot) uint8_t bufB[sizeof(ActionMotiveSnapshot)];
        for (size_t i = 0; i < sizeof(bufA); ++i) bufA[i] = bufB[i] = static_cast<uint8_t>(rng());

        auto *const personA = isNull ? nullptr : reinterpret_cast<ifaces::cITSPerson *>(&stA.personBox);
        auto *const personB = isNull ? nullptr : reinterpret_cast<ifaces::cITSPerson *>(&stB.personBox);

        gSnap = &stA;
        ActionMotiveSnapshot *retA = orig(bufA, personA);
        gSnap = &stB;
        ActionMotiveSnapshot *retB = (seed & 1) ? cTSPersonHookAdapters::ConstructActionMotiveSnapshot(bufB, nullptr, personB)
                                                : ::new (bufB) ActionMotiveSnapshot(personB);
        gSnap = nullptr;

        ++ctx.cases;
        if (retA != reinterpret_cast<ActionMotiveSnapshot *>(bufA) ||
            retB != reinterpret_cast<ActionMotiveSnapshot *>(bufB))
            ctx.Fail("ConstructActionMotiveSnapshot seed %u: return ptr mismatch", seed);
        if (stA.trace != stB.trace)
            ctx.Fail("ConstructActionMotiveSnapshot seed %u: trace mismatch (%zu vs %zu)", seed, stA.trace.size(),
                     stB.trace.size());
        if (std::memcmp(bufA, bufB, sizeof(bufA)) != 0)
            ctx.Fail("ConstructActionMotiveSnapshot seed %u (null=%d): bytes differ", seed, isNull ? 1 : 0);
    }
}

// ============================================================================
// 2. ActionStatsRecord::~ActionStatsRecord (0x526930)
// ============================================================================

DIFF_TEST(TSPerson7_DestructActionStatsRecord, 0x526930)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::DeleteRecorder deletes;
    const auto orig = ctx.Original<void(__thiscall *)(ActionStatsRecord *)>(0x526930);

    auto makeString = [](uint32_t kind, std::mt19937 &rng) {
        std::string s;
        size_t len = 0;
        if (kind == 0) len = 0;
        else if (kind == 1) len = 1 + Pick(rng, 15);
        else if (kind == 2) len = 16 + Pick(rng, 64);
        else len = 4100 + Pick(rng, 256); // >= 0x1000 big-block alignment path
        s.resize(len);
        for (size_t i = 0; i < len; ++i) s[i] = static_cast<char>('a' + (rng() % 26));
        return s;
    };

    for (uint32_t seed = 0; seed < 160; ++seed) {
        std::mt19937 rng(seed ^ 0x526930u);
        const uint32_t objKind = seed < 64 ? (seed & 3u) : Pick(rng, 4);
        const uint32_t intKind = seed < 64 ? ((seed >> 2) & 3u) : Pick(rng, 4);
        const uint32_t sampKind = seed < 64 ? ((seed >> 4) & 3u) : Pick(rng, 4);

        const std::string objText = makeString(objKind, rng);
        const std::string intText = makeString(intKind, rng);
        const size_t sampCount = sampKind == 0 ? 0 : (sampKind == 1 ? 1 : (sampKind == 2 ? 4 : 54)); // 54*80=4320 >= 4096

        alignas(ActionStatsRecord) uint8_t bufA[sizeof(ActionStatsRecord)];
        alignas(ActionStatsRecord) uint8_t bufB[sizeof(ActionStatsRecord)];
        std::memset(bufA, 0xaa, sizeof(bufA));
        std::memset(bufB, 0xaa, sizeof(bufB));

        auto buildRecord = [&](uint8_t *buf) {
            auto *r = reinterpret_cast<ActionStatsRecord *>(buf);
            r->mObjectGuid = 0x11223344u;
            r->mInteractionIndex = 7u;
            ::new (&r->mObjectName) cRZString(objText);
            ::new (&r->mInteractionName) cRZString(intText);
            ::new (&r->mSamples) std::vector<ActionStatsSample>(sampCount);
            return r;
        };

        difftest::AllocationCounter allocs;
        ActionStatsRecord *recA = buildRecord(bufA);
        ActionStatsRecord *recB = buildRecord(bufB);

        std::vector<uint32_t> sizesA, sizesB;
        {
            difftest::NotCounted nc;
            sizesA.reserve(8);
            sizesB.reserve(8);
        }

        deletes.Begin();
        orig(recA);
        deletes.End();
        {
            difftest::NotCounted nc;
            for (int i = 0; i < deletes.Count(); ++i) sizesA.push_back(deletes.At(i).size);
        }
        deletes.Release();

        deletes.Begin();
        if (seed & 1) cTSPersonHookAdapters::DestructActionStatsRecord(recB, nullptr);
        else recB->~ActionStatsRecord();
        deletes.End();
        {
            difftest::NotCounted nc;
            for (int i = 0; i < deletes.Count(); ++i) sizesB.push_back(deletes.At(i).size);
        }
        deletes.Release();

        ++ctx.cases;
        if (sizesA != sizesB)
            ctx.Fail("DestructActionStatsRecord seed %u (kinds=%u,%u,%u): delete sizes mismatch (%zu vs %zu)", seed,
                     objKind, intKind, sampKind, sizesA.size(), sizesB.size());
        if (!recA->mSamples.empty() || !recB->mSamples.empty() || recA->mSamples.capacity() != 0 ||
            recB->mSamples.capacity() != 0)
            ctx.Fail("DestructActionStatsRecord seed %u: mSamples not tidied", seed);
        if (!recA->mObjectName.mString.empty() || !recB->mObjectName.mString.empty() ||
            !recA->mInteractionName.mString.empty() || !recB->mInteractionName.mString.empty())
            ctx.Fail("DestructActionStatsRecord seed %u: strings not cleared", seed);
        if (recA->mObjectName.VTableWordForBuilders() != cRZString::GameVTable() ||
            recB->mObjectName.VTableWordForBuilders() != cRZString::OwnVTable())
            ctx.Fail("DestructActionStatsRecord seed %u: mObjectName vtable mismatch", seed);
        if (recA->mInteractionName.VTableWordForBuilders() != cRZString::GameVTable() ||
            recB->mInteractionName.VTableWordForBuilders() != cRZString::OwnVTable())
            ctx.Fail("DestructActionStatsRecord seed %u: mInteractionName vtable mismatch", seed);
        if (allocs.Blocks() != 0)
            ctx.Fail("DestructActionStatsRecord seed %u: leaked %lld blocks", seed,
                     static_cast<long long>(allocs.Blocks()));
    }
}

// ============================================================================
// 3 & 4. Shared fakes for FindOrCreatePersonState (0x526c90) & RecordPersonAction (0x5275c0)
// ============================================================================

struct ActionStatsWorld;
ActionStatsWorld *gASW = nullptr;

// Real virtual-base routing aggregate fake (exact MSVC vbptr + cIEdithObjectAggregate layout).
#pragma warning(push)
#pragma warning(disable : 4250)
struct FakeRoutingAgg : cITSRoutingObjectAggregate {
    uint32_t mRefCount = 0;
    uint8_t mHasRoute = 0;
    std::vector<uint32_t> *mTrace = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        difftest::NotCounted nc;
        if (mTrace) mTrace->push_back(0x9001u);
        return ++mRefCount;
    }
    uint32_t Release() override
    {
        difftest::NotCounted nc;
        if (mTrace) mTrace->push_back(0x9002u);
        return --mRefCount;
    }
    void SetEdithObject(cIGZUnknown *) override {} uint8_t QueryEdithObject(uint32_t, void **) override { return 0; }
    void SetOwnerFlags() override {} void Detach() override {} uint8_t ObjectRemoved(uint32_t) override { return 0; }
    uint8_t PlaceAndApply(uint32_t) override { return 0; } void EnsureLoaded() override {}
    void UnidentifiedAggregateSlot10() override {} void LoadOrQueueModel() override {} void Activate(uint32_t) override {}
    void UnidentifiedAggregateSlot13() override {} void UpdateRequests(uint32_t) override {}
    uint8_t RunPrimitive(void *, void *, int32_t *) override { return 0; } void AfterPrimitive(void *, void *) override {}
    void UnidentifiedAggregateSlot17() override {} uint8_t LoadFromFileRef(cITSObjectFileRef *) override { return 0; }
    uint8_t SaveToFileRef(cITSObjectFileRef *) override { return 0; }
    uint8_t HasRoute() override
    {
        difftest::NotCounted nc;
        if (mTrace) mTrace->push_back(0x9100u);
        return mHasRoute;
    }
    // Unused cITSRoutingObjectAggregate pure virtuals (never called by 0x5275c0).
    uint8_t HasRouteAndAskedOtherToMove() override { return 0; }
    void ClearRouteFlags() override {} void UnidentifiedSlot3() override {} void ClearRouteFlagsAgain() override {}
    void StopRouting() override {} cITSRoute *CurrentRoute() override { return nullptr; }
    void PushRoute(cITSRoute *) override {} void PopRoute() override {} void PopAllRoutes() override {}
    void ClearRouteState() override {} uint8_t HasRouteInState(int16_t) override { return 0; }
    uint8_t SetTargetIfRouting(const int16_t *) override { return 0; } float SecondsSinceStart() override { return 0.0f; }
    void RunPortalTreeAhead(int32_t, uint32_t) override {}
    uint8_t StepAsideFor(cITSRoutingObjectAggregate *, cITSRoute *, int16_t, int16_t) override { return 0; }
    uint8_t StepAside(int32_t) override { return 0; } uint8_t HasSlotObstacle() override { return 0; }
    void AddFootprintObstacles() override {} void RemoveSlotObstacle() override {}
    uint8_t UpdateFootprint(bool) override { return 0; } void SetKeptRoute(cIGZUnknown *) override {}
    cIGZUnknown *GetKeptRoute() override { return nullptr; } void AddOwnedObject(int16_t) override {}
    void UnidentifiedSlot25() override {} cITSRoute *FirstRoute() override { return nullptr; }
    uint8_t ReadFromStream(cIGZIStream *) override { return 0; } uint8_t WriteToStream(cIGZOStream *) override { return 0; }
    uint32_t PlanStep(routing::cTSRouteStep *) override { return 0; }
    uint8_t OfferToObject(void *, int16_t, int16_t, int16_t) override { return 0; }
    uint8_t PushStepAsideRoute(routing::cTSRouteStep *, cITSRoutingObjectAggregate *) override { return 0; }
    uint32_t RunGoToSlotPrimitive(void *, const uint8_t *) override { return 0; }
    uint32_t RunApproachPrimitive(void *, const uint8_t *) override { return 0; }
    uint32_t RunTurnTowardsPrimitive(void *, const uint8_t *) override { return 0; }
    uint32_t RunPrimitive7D(void *, const uint8_t *) override { return 0; }
};
#pragma warning(pop)

struct ActionStatsWorld {
    struct Box {
        void **vt;
        uint32_t tag;
    };

    void *personVt[172] = {};
    void *simObjVt[64] = {};
    void *simInfoVt[32] = {};
    void *motivesVt[18] = {};
    void *treeSimVt[40] = {};
    void *curIntVt[81] = {};
    void *prevIntVt[81] = {};
    void *stackObjVt[64] = {};
    void *stackInfoVt[32] = {};
    void *stackMasterVt[32] = {};
    void *globalsVt[32] = {};
    void *simVt[24] = {};
    void *defTableVt[32] = {};
    void *selectorVt[64] = {};
    void *selectorMasterVt[64] = {};

    Box person{personVt, 0};
    Box simObj{simObjVt, 0};
    Box simInfo{simInfoVt, 0};
    Box motives{motivesVt, 0};
    Box treeSim{treeSimVt, 0};
    Box curInt{curIntVt, 0};
    Box prevInt{prevIntVt, 0};
    Box stackObj0{stackObjVt, 0};
    Box stackObj1{stackObjVt, 1};
    Box stackInfo0{stackInfoVt, 0};
    Box stackInfo1{stackInfoVt, 1};
    Box stackMaster0{stackMasterVt, 0};
    Box stackMaster1{stackMasterVt, 1};
    Box globals{globalsVt, 0};
    Box simulator{simVt, 0};
    Box defTable{defTableVt, 0};
    Box selector{selectorVt, 0};
    Box selectorMaster{selectorMasterVt, 0};
    FakeRoutingAgg routingAgg;

    // Per-tick inputs.
    uint32_t simGuid = 0;
    uint32_t simObjId = 0;
    uint32_t personDataA0 = 0;
    uint16_t personData[cTSPersonITS::kPersonDataCount] = {};
    float motiveVals[2][16] = {}; // [snapCallIndex % 2][motive]
    uint32_t snapCalls = 0;

    // Two stack-object query results (first vs second call to GetStackObject in one tick).
    bool hasStackObj[2] = {false, false};
    uint32_t stackMasterGuid[2] = {0, 0};
    uint32_t stackObjId[2] = {0, 0};
    int32_t interactionIdx[2] = {-1, -1};
    uint32_t getStackObjCalls = 0;

    uint8_t prevBranchFlag = 0;
    int32_t simTicks = 0;
    int16_t simHour = 0;
    int16_t simMinute = 0;
    uint32_t findRoutingRet = 0;
    bool findRoutingWritesOut = false;
    uint16_t currentOpcode = 0;
    bool hasDefSelector = false;
    std::string catalogName;
    uint32_t garbage = 0;

    std::vector<uint32_t> trace;
};

void *__fastcall AswPersonGetSimObject(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x1008u);
    return &gASW->simObj;
}
void *__fastcall AswPersonGetTreeSim(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x1009u);
    return &gASW->treeSim;
}
uint32_t __fastcall AswPersonGetPersonData(void *, void *, uint32_t field, uint32_t flag)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x100au);
    gASW->trace.push_back(field);
    gASW->trace.push_back(flag);
    return gASW->personDataA0;
}
uint16_t *__fastcall AswPersonGetDataTable(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x100cu);
    return gASW->personData;
}
void *__fastcall AswPersonGetMotives(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x1011u);
    ++gASW->snapCalls;
    return &gASW->motives;
}
void *__fastcall AswPersonGetPrevInt(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x1083u);
    return &gASW->prevInt;
}
void *__fastcall AswPersonGetCurInt(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x1084u);
    return &gASW->curInt;
}
uint32_t __fastcall AswSimObjFindModel(void *, void *, uint32_t clsId, uint32_t iid, void **out)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x2009u);
    gASW->trace.push_back(clsId);
    gASW->trace.push_back(iid);
    if (gASW->findRoutingWritesOut) {
        gASW->routingAgg.mRefCount += 1;
        *out = static_cast<cITSRoutingObjectAggregate *>(&gASW->routingAgg);
    }
    return gASW->findRoutingRet;
}
uint32_t __fastcall AswSimObjGetId(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x202fu);
    return gASW->simObjId;
}
void *__fastcall AswSimObjGetInfo(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x203du);
    return &gASW->simInfo;
}
uint32_t __fastcall AswSimInfoGetDataId(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x301cu);
    return gASW->simGuid;
}
float __fastcall AswMotivesGetMotive(void *, void *, uint32_t index)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x4009u);
    gASW->trace.push_back(index);
    const uint32_t set = gASW->snapCalls > 0 ? ((gASW->snapCalls - 1u) & 1u) : 0u;
    return index < 16 ? gASW->motiveVals[set][index] : 0.0f;
}
uint32_t __fastcall AswTreeSimGetOpcode(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x5018u);
    return (gASW->garbage & 0xffff0000u) | gASW->currentOpcode;
}
void *__fastcall AswCurIntGetStackObj(void *, void *)
{
    difftest::NotCounted nc;
    const uint32_t idx = gASW->getStackObjCalls < 2 ? gASW->getStackObjCalls : 1u;
    ++gASW->getStackObjCalls;
    gASW->trace.push_back(0x6010u);
    gASW->trace.push_back(idx);
    if (!gASW->hasStackObj[idx]) return nullptr;
    return idx == 0 ? &gASW->stackObj0 : &gASW->stackObj1;
}
int32_t __fastcall AswCurIntGetId(void *, void *)
{
    difftest::NotCounted nc;
    const uint32_t idx = gASW->getStackObjCalls > 0 ? ((gASW->getStackObjCalls - 1u) < 2 ? (gASW->getStackObjCalls - 1u) : 1u) : 0u;
    gASW->trace.push_back(0x6012u);
    return gASW->interactionIdx[idx];
}
uint32_t __fastcall AswPrevIntGetBranchFlag(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x612bu);
    return (gASW->garbage & 0xffffff00u) | gASW->prevBranchFlag;
}
uint32_t __fastcall AswStackObjGetId(void *self, void *)
{
    difftest::NotCounted nc;
    const uint32_t tag = static_cast<ActionStatsWorld::Box *>(self)->tag;
    gASW->trace.push_back(0x702fu);
    gASW->trace.push_back(tag);
    return gASW->stackObjId[tag];
}
void *__fastcall AswStackObjGetInfo(void *self, void *)
{
    difftest::NotCounted nc;
    const uint32_t tag = static_cast<ActionStatsWorld::Box *>(self)->tag;
    gASW->trace.push_back(0x703du);
    gASW->trace.push_back(tag);
    return tag == 0 ? &gASW->stackInfo0 : &gASW->stackInfo1;
}
void *__fastcall AswStackInfoGetLinked(void *self, void *)
{
    difftest::NotCounted nc;
    const uint32_t tag = static_cast<ActionStatsWorld::Box *>(self)->tag;
    gASW->trace.push_back(0x711bu);
    gASW->trace.push_back(tag);
    return tag == 0 ? &gASW->stackMaster0 : &gASW->stackMaster1;
}
uint32_t __fastcall AswStackMasterGetDataId(void *self, void *)
{
    difftest::NotCounted nc;
    const uint32_t tag = static_cast<ActionStatsWorld::Box *>(self)->tag;
    gASW->trace.push_back(0x721cu);
    gASW->trace.push_back(tag);
    return gASW->stackMasterGuid[tag];
}
void *__fastcall AswGlobalsGetSim(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x8003u);
    return &gASW->simulator;
}
void *__fastcall AswGlobalsGetDefTable(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x8018u);
    return &gASW->defTable;
}
uint32_t __fastcall AswSimGetGlobal(void *, void *, int32_t idx)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x810fu);
    gASW->trace.push_back(static_cast<uint32_t>(idx));
    const int16_t val = (idx == 0) ? gASW->simHour : gASW->simMinute;
    return (gASW->garbage & 0xffff0000u) | static_cast<uint16_t>(val);
}
int32_t __fastcall AswSimGetTicks(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x8112u);
    return gASW->simTicks;
}
void *__fastcall AswDefTableFindRecord(void *, void *, uint32_t guid)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x820eu);
    gASW->trace.push_back(guid);
    return gASW->hasDefSelector ? &gASW->selector : nullptr;
}
void *__fastcall AswSelectorGetMaster(void *, void *)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x831bu);
    return &gASW->selectorMaster;
}
void *__fastcall AswSelectorGetTreeTable(void *, void *, uint32_t notify)
{
    difftest::NotCounted nc;
    gASW->trace.push_back(0x831du);
    gASW->trace.push_back(notify & 0xffu);
    return nullptr;
}
uint32_t __fastcall AswSelectorMasterCopyName(void *, void *, cRZString *out)
{
    {
        difftest::NotCounted nc;
        gASW->trace.push_back(0x8431u);
    }
    out->mString = gASW->catalogName;
    return 1;
}

void WireActionStatsWorld(ActionStatsWorld &w)
{
    w.personVt[8] = reinterpret_cast<void *>(&AswPersonGetSimObject);
    w.personVt[9] = reinterpret_cast<void *>(&AswPersonGetTreeSim);
    w.personVt[10] = reinterpret_cast<void *>(&AswPersonGetPersonData);
    w.personVt[12] = reinterpret_cast<void *>(&AswPersonGetDataTable);
    w.personVt[17] = reinterpret_cast<void *>(&AswPersonGetMotives);
    w.personVt[131] = reinterpret_cast<void *>(&AswPersonGetPrevInt);
    w.personVt[132] = reinterpret_cast<void *>(&AswPersonGetCurInt);
    w.simObjVt[9] = reinterpret_cast<void *>(&AswSimObjFindModel);
    w.simObjVt[47] = reinterpret_cast<void *>(&AswSimObjGetId);
    w.simObjVt[61] = reinterpret_cast<void *>(&AswSimObjGetInfo);
    w.simInfoVt[28] = reinterpret_cast<void *>(&AswSimInfoGetDataId);
    w.motivesVt[9] = reinterpret_cast<void *>(&AswMotivesGetMotive);
    w.treeSimVt[24] = reinterpret_cast<void *>(&AswTreeSimGetOpcode);
    w.curIntVt[16] = reinterpret_cast<void *>(&AswCurIntGetStackObj);
    w.curIntVt[18] = reinterpret_cast<void *>(&AswCurIntGetId);
    w.prevIntVt[43] = reinterpret_cast<void *>(&AswPrevIntGetBranchFlag);
    w.stackObjVt[47] = reinterpret_cast<void *>(&AswStackObjGetId);
    w.stackObjVt[61] = reinterpret_cast<void *>(&AswStackObjGetInfo);
    w.stackInfoVt[27] = reinterpret_cast<void *>(&AswStackInfoGetLinked);
    w.stackMasterVt[28] = reinterpret_cast<void *>(&AswStackMasterGetDataId);
    w.globalsVt[3] = reinterpret_cast<void *>(&AswGlobalsGetSim);
    w.globalsVt[24] = reinterpret_cast<void *>(&AswGlobalsGetDefTable);
    w.simVt[15] = reinterpret_cast<void *>(&AswSimGetGlobal);
    w.simVt[18] = reinterpret_cast<void *>(&AswSimGetTicks);
    w.defTableVt[14] = reinterpret_cast<void *>(&AswDefTableFindRecord);
    w.selectorVt[27] = reinterpret_cast<void *>(&AswSelectorGetMaster);
    w.selectorVt[29] = reinterpret_cast<void *>(&AswSelectorGetTreeTable);
    w.selectorMasterVt[49] = reinterpret_cast<void *>(&AswSelectorMasterCopyName);
    w.routingAgg.mTrace = &w.trace;
}

bool SnapshotsEqual(const ActionMotiveSnapshot &a, const ActionMotiveSnapshot &b)
{
    if (a.mSimGuid != b.mSimGuid || a.mPersonDataA0 != b.mPersonDataA0) return false;
    for (size_t i = 0; i < 9; ++i) {
        if (std::bit_cast<uint32_t>(a.mMotives[i]) != std::bit_cast<uint32_t>(b.mMotives[i])) return false;
    }
    return std::bit_cast<uint32_t>(a.mMotive0) == std::bit_cast<uint32_t>(b.mMotive0) &&
           std::bit_cast<uint32_t>(a.mMotive1) == std::bit_cast<uint32_t>(b.mMotive1);
}

bool SamplesEqual(const ActionStatsSample &a, const ActionStatsSample &b, bool checkUninitInFind)
{
    if (!SnapshotsEqual(a.mSnapshot, b.mSnapshot)) return false;
    if (a.mTickCount != b.mTickCount || a.mOpcode6ATicks != b.mOpcode6ATicks ||
        a.mRoutingTicks != b.mRoutingTicks || a.mStartTick != b.mStartTick)
        return false;
    if (!checkUninitInFind) {
        if (a.mSimTimeMinutes != b.mSimTimeMinutes || a.mBranchFlag != b.mBranchFlag) return false;
    }
    return true;
}

bool PersonStatesEqual(const PersonActionState &a, const PersonActionState &b, bool fromFindOnly)
{
    if (a.mSimGuid != b.mSimGuid || a.mSimObjectId != b.mSimObjectId || a.mObjectGuid != b.mObjectGuid ||
        a.mObjectId != b.mObjectId || a.mInteractionIndex != b.mInteractionIndex)
        return false;
    if (!SamplesEqual(a.mSample, b.mSample, fromFindOnly)) return false;
    return std::memcmp(a.mPersonData, b.mPersonData, sizeof(a.mPersonData)) == 0;
}

// ============================================================================
// 3. ActionStatsTracker::FindOrCreatePersonState (0x526c90)
// ============================================================================

DIFF_TEST(TSPerson7_FindOrCreatePersonState, 0x526c90)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::DeleteRecorder deletes;
    const auto orig = ctx.Original<PersonActionState *(__thiscall *)(ActionStatsTracker *, void *)>(0x526c90);

    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed ^ 0x526c90u);
        const uint32_t initialCount = seed < 16 ? (seed % 10) : Pick(rng, 10);
        const bool preReserve = Chance(rng, 2);
        const bool wantNullMatch = initialCount > 0 && Chance(rng, 8);
        const bool wantHit = wantNullMatch || (initialCount > 0 && Chance(rng, 2));
        const uint32_t hitIdx = initialCount > 0 ? Pick(rng, initialCount) : 0;

        ActionStatsWorld wA, wB;
        WireActionStatsWorld(wA);
        WireActionStatsWorld(wB);
        wA.trace.reserve(128);
        wB.trace.reserve(128);

        wA.simGuid = wB.simGuid = wantNullMatch ? 0u : (0x1000u + Pick(rng, 5));
        const uint16_t targetObjId = wantNullMatch ? 0u : static_cast<uint16_t>(10 + Pick(rng, 5));
        wA.simObjId = wB.simObjId = (rng() & 0xffff0000u) | targetObjId;
        for (size_t i = 0; i < cTSPersonITS::kPersonDataCount; ++i)
            wA.personData[i] = wB.personData[i] = static_cast<uint16_t>(rng());

        difftest::AllocationCounter allocs;
        {
            ActionStatsTracker tA{}, tB{};
            if (preReserve) {
                tA.mPersonStates.reserve(initialCount + 2);
                tB.mPersonStates.reserve(initialCount + 2);
            }
            for (uint32_t i = 0; i < initialCount; ++i) {
                PersonActionState st{};
                if (wantHit && i == hitIdx) {
                    st.mSimGuid = wantNullMatch ? 0u : wA.simGuid;
                    st.mSimObjectId = wantNullMatch ? 0u : targetObjId;
                } else {
                    // Mix partial matches (same guid different id, different guid same id) and full misses.
                    const uint32_t kind = Pick(rng, 3);
                    st.mSimGuid = kind == 0 ? wA.simGuid : (wA.simGuid + 1u + i);
                    st.mSimObjectId =
                        kind == 1 ? targetObjId : static_cast<uint16_t>(targetObjId + 1u + i);
                }
                st.mObjectGuid = rng();
                st.mObjectId = static_cast<uint16_t>(rng());
                st.mInteractionIndex = static_cast<int32_t>(rng());
                tA.mPersonStates.push_back(st);
                tB.mPersonStates.push_back(st);
            }

            auto *const argA = wantNullMatch ? nullptr : reinterpret_cast<ifaces::cITSPerson *>(&wA.person);
            auto *const argB = wantNullMatch ? nullptr : reinterpret_cast<ifaces::cITSPerson *>(&wB.person);

            gASW = &wA;
            PersonActionState *retA = orig(&tA, argA);
            gASW = &wB;
            PersonActionState *retB = tB.FindOrCreatePersonState(argB);
            gASW = nullptr;

            ++ctx.cases;
            const ptrdiff_t idxA = retA - tA.mPersonStates.data();
            const ptrdiff_t idxB = retB - tB.mPersonStates.data();
            if (idxA != idxB)
                ctx.Fail("FindOrCreatePersonState seed %u: returned index %td vs %td", seed, idxA, idxB);
            if (wA.trace != wB.trace)
                ctx.Fail("FindOrCreatePersonState seed %u: trace mismatch (%zu vs %zu)", seed, wA.trace.size(),
                         wB.trace.size());
            if (tA.mPersonStates.size() != tB.mPersonStates.size() ||
                tA.mPersonStates.capacity() != tB.mPersonStates.capacity())
                ctx.Fail("FindOrCreatePersonState seed %u: size/cap mismatch (%zu/%zu vs %zu/%zu)", seed,
                         tA.mPersonStates.size(), tA.mPersonStates.capacity(), tB.mPersonStates.size(),
                         tB.mPersonStates.capacity());
            if (tA.mPersonStates.size() == tB.mPersonStates.size()) {
                for (size_t i = 0; i < tA.mPersonStates.size(); ++i) {
                    if (!PersonStatesEqual(tA.mPersonStates[i], tB.mPersonStates[i], true))
                        ctx.Fail("FindOrCreatePersonState seed %u: state[%zu] differs", seed, i);
                }
            }
        }
        if (allocs.Blocks() != 0)
            ctx.Fail("FindOrCreatePersonState seed %u: leaked %lld blocks", seed,
                     static_cast<long long>(allocs.Blocks()));
    }
}

// ============================================================================
// 4. ActionStatsTracker::RecordPersonAction (0x5275c0)
// ============================================================================

DIFF_TEST(TSPerson7_RecordPersonAction, 0x5275c0)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::DeleteRecorder deletes;
    const auto orig = ctx.Original<void(__thiscall *)(ActionStatsTracker *, void *)>(0x5275c0);

    static constexpr uint32_t kGuids[] = {0u, 0x1111u, 0x2222u, 0x3333u};
    static constexpr uint16_t kObjIds[] = {0u, 10u, 20u};
    static constexpr int32_t kIntIdx[] = {-1, 0, 1, 2};
    static constexpr uint16_t kOpcodes[] = {0x69u, 0x6au, 0x6bu, 0xffffu};
    static constexpr const char *kCatNames[] = {"Chair", "A very long catalog object name exceeding SSO buffer"};

    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed ^ 0x5275c0u);
        const uint8_t enabled = (seed < 20 && (seed % 5 == 0)) ? 0u : (Chance(rng, 10) ? 0u : 1u);
        const uint8_t recordDeltas = (seed & 1u) ? 1u : 0u;
        const uint32_t ticks = 1u + Pick(rng, 6);

        ActionStatsWorld wA, wB;
        WireActionStatsWorld(wA);
        WireActionStatsWorld(wB);
        wA.trace.reserve(1024);
        wB.trace.reserve(1024);

        difftest::AllocationCounter allocs;
        {
            ActionStatsTracker tA{}, tB{};
            tA.mEnabled = tB.mEnabled = enabled;
            tA.mRecordDeltas = tB.mRecordDeltas = recordDeltas;

            for (uint32_t tick = 0; tick < ticks; ++tick) {
                wA.getStackObjCalls = wB.getStackObjCalls = 0;
                wA.snapCalls = wB.snapCalls = 0;
                wA.garbage = wB.garbage = rng();

                // Pick one of 2 Sims so multi-person state lookup & append are both hit.
                const uint32_t simIdx = Pick(rng, 2);
                wA.simGuid = wB.simGuid = 0x5000u + simIdx;
                wA.simObjId = wB.simObjId = (rng() & 0xffff0000u) | static_cast<uint16_t>(100u + simIdx);
                wA.personDataA0 = wB.personDataA0 = (rng() & 0xffff0000u) | static_cast<uint16_t>(rng());
                for (size_t i = 0; i < cTSPersonITS::kPersonDataCount; ++i)
                    wA.personData[i] = wB.personData[i] = static_cast<uint16_t>(rng());

                for (int s = 0; s < 2; ++s) {
                    for (int m = 0; m < 16; ++m) {
                        const float v = static_cast<float>(static_cast<int32_t>(Pick(rng, 401)) - 200) * 0.5f;
                        wA.motiveVals[s][m] = wB.motiveVals[s][m] = v;
                    }
                }

                // Stack object results for query 0 and query 1 (sometimes differing to test re-query at 0x52786d).
                const bool stack0 = !Chance(rng, 4);
                const bool stack1 = Chance(rng, 5) ? !stack0 : stack0;
                wA.hasStackObj[0] = wB.hasStackObj[0] = stack0;
                wA.hasStackObj[1] = wB.hasStackObj[1] = stack1;
                for (int q = 0; q < 2; ++q) {
                    wA.stackMasterGuid[q] = wB.stackMasterGuid[q] = PickOf(rng, kGuids);
                    wA.stackObjId[q] = wB.stackObjId[q] = (rng() & 0xffff0000u) | PickOf(rng, kObjIds);
                    wA.interactionIdx[q] = wB.interactionIdx[q] = PickOf(rng, kIntIdx);
                }

                wA.prevBranchFlag = wB.prevBranchFlag = Chance(rng, 2) ? 1u : 0u;
                wA.simTicks = wB.simTicks = static_cast<int32_t>(rng());
                wA.simHour = wB.simHour = static_cast<int16_t>(static_cast<int32_t>(Pick(rng, 30)) - 3);
                wA.simMinute = wB.simMinute = static_cast<int16_t>(static_cast<int32_t>(Pick(rng, 70)) - 5);

                const uint32_t routingMode = Pick(rng, 4);
                wA.findRoutingRet = wB.findRoutingRet = (routingMode < 2) ? ((rng() & 0xffffff00u) | 1u) : (rng() & 0xffffff00u);
                wA.findRoutingWritesOut = wB.findRoutingWritesOut = (routingMode < 2) || (routingMode == 2);
                wA.routingAgg.mHasRoute = wB.routingAgg.mHasRoute = (routingMode == 0) ? 1u : 0u;
                wA.currentOpcode = wB.currentOpcode = PickOf(rng, kOpcodes);
                wA.hasDefSelector = wB.hasDefSelector = Chance(rng, 2);
                {
                    difftest::NotCounted nc;
                    wA.catalogName = wB.catalogName = PickOf(rng, kCatNames);
                }

                {
                    CellScope globalsScope(0x10cc288, &wA.globals);
                    gASW = &wA;
                    orig(&tA, &wA.person);
                    gASW = nullptr;
                }
                {
                    CellScope globalsScope(0x10cc288, &wB.globals);
                    gASW = &wB;
                    tB.RecordPersonAction(reinterpret_cast<ifaces::cITSPerson *>(&wB.person));
                    gASW = nullptr;
                }
            }

            ++ctx.cases;
            if (wA.trace != wB.trace)
                ctx.Fail("RecordPersonAction seed %u: trace mismatch (%zu vs %zu)", seed, wA.trace.size(),
                         wB.trace.size());
            if (wA.routingAgg.mRefCount != 0 || wB.routingAgg.mRefCount != 0)
                ctx.Fail("RecordPersonAction seed %u: routing refcount leak (%u vs %u)", seed, wA.routingAgg.mRefCount,
                         wB.routingAgg.mRefCount);
            if (tA.mRecords.size() != tB.mRecords.size()) {
                ctx.Fail("RecordPersonAction seed %u: mRecords size %zu vs %zu", seed, tA.mRecords.size(),
                         tB.mRecords.size());
            } else {
                for (size_t i = 0; i < tA.mRecords.size(); ++i) {
                    const auto &rA = tA.mRecords[i];
                    const auto &rB = tB.mRecords[i];
                    if (rA.mObjectGuid != rB.mObjectGuid || rA.mInteractionIndex != rB.mInteractionIndex ||
                        rA.mObjectName.mString != rB.mObjectName.mString ||
                        rA.mInteractionName.mString != rB.mInteractionName.mString ||
                        rA.mSamples.size() != rB.mSamples.size()) {
                        ctx.Fail("RecordPersonAction seed %u: record[%zu] metadata differs", seed, i);
                    } else {
                        for (size_t j = 0; j < rA.mSamples.size(); ++j) {
                            if (!SamplesEqual(rA.mSamples[j], rB.mSamples[j], false))
                                ctx.Fail("RecordPersonAction seed %u: record[%zu].sample[%zu] differs", seed, i, j);
                        }
                    }
                }
            }
            if (tA.mPersonStates.size() != tB.mPersonStates.size()) {
                ctx.Fail("RecordPersonAction seed %u: mPersonStates size %zu vs %zu", seed, tA.mPersonStates.size(),
                         tB.mPersonStates.size());
            } else {
                for (size_t i = 0; i < tA.mPersonStates.size(); ++i) {
                    if (!PersonStatesEqual(tA.mPersonStates[i], tB.mPersonStates[i], false))
                        ctx.Fail("RecordPersonAction seed %u: personState[%zu] differs", seed, i);
                }
            }
        }
        if (allocs.Blocks() != 0)
            ctx.Fail("RecordPersonAction seed %u: leaked %lld blocks", seed, static_cast<long long>(allocs.Blocks()));
    }
}

// ============================================================================
// 5. cTSPerson::UpdateMoodFromInventory (0x523970)
// ============================================================================

struct MoodInvWorld;
MoodInvWorld *gMIW = nullptr;

struct MoodInvToken {
    void **vt = nullptr;
    uint32_t index = 0;
    uint32_t guid = 0;
    uint32_t propCount = 0;
    uint16_t flags[2] = {0, 0}; // allow varying flags between first and second GetFlags call
    uint32_t flagsCallCount = 0;
    int16_t props[16] = {};
};

struct MoodInvWorld {
    alignas(16) uint8_t personBuf[sizeof(cTSPerson)];
    void *itsVt[172] = {};
    void *simObjVt[64] = {};
    void *objInfoVt[32] = {};
    void *invVt[51] = {};
    void *tokVt[31] = {};
    void *msgSrvVt[16] = {};

    struct Box {
        void **vt;
    };
    Box simObj{simObjVt};
    Box objInfo{objInfoVt};
    Box invBox{invVt};
    Box msgSrvBox{msgSrvVt};

    static constexpr uint32_t kMaxTokens = 12;
    MoodInvToken tokens[kMaxTokens];
    cITSInventoryToken *tokenPtrs[kMaxTokens] = {}; // raw pointers laid out identically to InventoryTokenList storage
    uint32_t tokenSlotCount = 0;

    bool hasInventory = true;
    bool secondInventoryNull = false;
    uint32_t getInvCalls = 0;
    uint32_t invRefs = 1;
    uint32_t areTokensDirty = 0;
    int32_t tokenCount[2] = {0, 0};
    uint32_t tokenCountCalls = 0;
    bool hasMsgServer = true;
    uint32_t simGuid = 0;
    uint32_t garbage = 0;

    std::vector<uint32_t> trace;
    std::vector<MoodEntry> entriesAtUpdateCall;

    MoodInvWorld() { std::memset(personBuf, 0, sizeof(personBuf)); }
    OurPerson *Person() { return reinterpret_cast<OurPerson *>(personBuf); }
};

void *__fastcall MiwPersonGetSimObject(void *, void *)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x1008u);
    return &gMIW->simObj;
}
void *__fastcall MiwPersonGetSimInventory(void *, void *)
{
    difftest::NotCounted nc;
    const uint32_t callIdx = gMIW->getInvCalls++;
    gMIW->trace.push_back(0x1092u);
    gMIW->trace.push_back(callIdx);
    if (!gMIW->hasInventory) return nullptr;
    if (callIdx > 0 && gMIW->secondInventoryNull) return nullptr;
    return &gMIW->invBox;
}
void *__fastcall MiwSimObjGetInfo(void *, void *)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x203du);
    return &gMIW->objInfo;
}
uint32_t __fastcall MiwObjInfoGetDataId(void *, void *)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x301cu);
    return gMIW->simGuid;
}
uint32_t __fastcall MiwInvAddRef(void *, void *)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x4001u);
    return ++gMIW->invRefs;
}
uint32_t __fastcall MiwInvRelease(void *, void *)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x4002u);
    return --gMIW->invRefs;
}
void __fastcall MiwInvSetTokensDirty(void *, void *, uint32_t dirty)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x400bu);
    gMIW->trace.push_back(dirty & 0xffu);
}
uint32_t __fastcall MiwInvAreTokensDirty(void *, void *)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x400du);
    return gMIW->areTokensDirty;
}
uint32_t __fastcall MiwInvPurgeMarked(void *, void *)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x4013u);
    return 1u;
}
void *__fastcall MiwInvTokensBegin(void *, void *, void **out)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x401cu);
    *out = gMIW->tokenPtrs;
    return out;
}
void *__fastcall MiwInvTokensEnd(void *, void *, void **out)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x401du);
    *out = gMIW->tokenPtrs + gMIW->tokenSlotCount;
    return out;
}
int32_t __fastcall MiwInvTokenCount(void *, void *)
{
    difftest::NotCounted nc;
    const uint32_t idx = gMIW->tokenCountCalls < 2 ? gMIW->tokenCountCalls++ : 1u;
    gMIW->trace.push_back(0x401fu);
    return gMIW->tokenCount[idx];
}
uint32_t __fastcall MiwTokGetGuid(void *self, void *)
{
    difftest::NotCounted nc;
    auto *t = static_cast<MoodInvToken *>(self);
    gMIW->trace.push_back(0x5006u);
    gMIW->trace.push_back(t->index);
    return t->guid;
}
uint32_t __fastcall MiwTokGetFlags(void *self, void *)
{
    difftest::NotCounted nc;
    auto *t = static_cast<MoodInvToken *>(self);
    const uint32_t which = t->flagsCallCount < 2 ? t->flagsCallCount++ : 1u;
    gMIW->trace.push_back(0x5008u);
    gMIW->trace.push_back(t->index);
    return (gMIW->garbage & 0xffff0000u) | t->flags[which];
}
void __fastcall MiwTokAddFlags(void *self, void *, uint32_t mask)
{
    difftest::NotCounted nc;
    auto *t = static_cast<MoodInvToken *>(self);
    gMIW->trace.push_back(0x500bu);
    gMIW->trace.push_back(t->index);
    gMIW->trace.push_back(mask & 0xffffu);
}
uint32_t __fastcall MiwTokGetPropCount(void *self, void *)
{
    difftest::NotCounted nc;
    auto *t = static_cast<MoodInvToken *>(self);
    gMIW->trace.push_back(0x5012u);
    gMIW->trace.push_back(t->index);
    return t->propCount;
}
uint32_t __fastcall MiwTokGetProp(void *self, void *, int32_t prop)
{
    difftest::NotCounted nc;
    auto *t = static_cast<MoodInvToken *>(self);
    gMIW->trace.push_back(0x5015u);
    gMIW->trace.push_back(t->index);
    gMIW->trace.push_back(static_cast<uint32_t>(prop & 0xffff));
    return (gMIW->garbage & 0xffff0000u) | static_cast<uint16_t>(t->props[prop & 15]);
}
uint32_t __fastcall MiwTokSetProp(void *self, void *, int32_t prop, int32_t val)
{
    difftest::NotCounted nc;
    auto *t = static_cast<MoodInvToken *>(self);
    gMIW->trace.push_back(0x5016u);
    gMIW->trace.push_back(t->index);
    gMIW->trace.push_back(static_cast<uint32_t>(prop & 0xffff));
    gMIW->trace.push_back(static_cast<uint32_t>(static_cast<uint16_t>(val)));
    t->props[prop & 15] = static_cast<int16_t>(val);
    return 1u;
}
uint32_t __fastcall MiwMsgPost(void *, void *, cRZMessage2Standard *msg, uint32_t urgent)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x6004u);
    gMIW->trace.push_back(urgent & 0xffu);
    if (msg) {
        gMIW->trace.push_back(msg->mType);
        gMIW->trace.push_back(msg->mData[0]);
        gMIW->trace.push_back(msg->mFlags);
        gMIW->trace.push_back(msg->mRefCount);
    }
    return 1u;
}

void __fastcall StandUpdateMoodFromEntries(cTSPerson *self, void *)
{
    difftest::NotCounted nc;
    gMIW->trace.push_back(0x5200d0u);
    gMIW->entriesAtUpdateCall.assign(self->mITS.mUnidentified5BC.begin(), self->mITS.mUnidentified5BC.end());
}

void WireMoodInvWorld(MoodInvWorld &w)
{
    w.itsVt[8] = reinterpret_cast<void *>(&MiwPersonGetSimObject);
    w.itsVt[146] = reinterpret_cast<void *>(&MiwPersonGetSimInventory);
    w.simObjVt[61] = reinterpret_cast<void *>(&MiwSimObjGetInfo);
    w.objInfoVt[28] = reinterpret_cast<void *>(&MiwObjInfoGetDataId);
    w.invVt[1] = reinterpret_cast<void *>(&MiwInvAddRef);
    w.invVt[2] = reinterpret_cast<void *>(&MiwInvRelease);
    w.invVt[11] = reinterpret_cast<void *>(&MiwInvSetTokensDirty);
    w.invVt[13] = reinterpret_cast<void *>(&MiwInvAreTokensDirty);
    w.invVt[19] = reinterpret_cast<void *>(&MiwInvPurgeMarked);
    w.invVt[28] = reinterpret_cast<void *>(&MiwInvTokensBegin);
    w.invVt[29] = reinterpret_cast<void *>(&MiwInvTokensEnd);
    w.invVt[31] = reinterpret_cast<void *>(&MiwInvTokenCount);
    w.tokVt[6] = reinterpret_cast<void *>(&MiwTokGetGuid);
    w.tokVt[8] = reinterpret_cast<void *>(&MiwTokGetFlags);
    w.tokVt[11] = reinterpret_cast<void *>(&MiwTokAddFlags);
    w.tokVt[18] = reinterpret_cast<void *>(&MiwTokGetPropCount);
    w.tokVt[21] = reinterpret_cast<void *>(&MiwTokGetProp);
    w.tokVt[22] = reinterpret_cast<void *>(&MiwTokSetProp);
    w.msgSrvVt[4] = reinterpret_cast<void *>(&MiwMsgPost);

    void *const itsVtPtr = w.itsVt;
    std::memcpy(w.personBuf + offsetof(cTSPerson, mITS), &itsVtPtr, sizeof(itsVtPtr));
    for (uint32_t i = 0; i < MoodInvWorld::kMaxTokens; ++i) {
        w.tokens[i].vt = w.tokVt;
        w.tokens[i].index = i;
    }
}

DIFF_TEST(TSPerson7_UpdateMoodFromInventory, 0x523970)
{
    svcfx::AllocatorScope allocator;
    shape::DeleteRecorder crtDeletes;
    shape::StandIn moodStand(0x5200d0, &cTSPerson::UpdateMoodFromEntries, &StandUpdateMoodFromEntries);

    // Warm GZServiceAllocator first-call cache before counting allocations.
    {
        MoodEntryVector warm(4);
    }

    const auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0x523970);
    const auto ours = reinterpret_cast<void(__thiscall *)(void *, uint32_t, uint32_t)>(
        const_cast<void *>(shape::CodeOf(&cTSPerson::UpdateMoodFromInventory)));

    static constexpr int16_t kEdgeProps[] = {-32768, -100, -10, -1, 0, 1, 10, 100, 32767};
    static constexpr uint16_t kFlagChoices[] = {0u, 1u, 2u, 3u, 6u, 7u, 0x8002u, 0x8003u};

    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed ^ 0x523970u);

        const bool tickTokens = seed < 16 ? ((seed & 1u) != 0) : Chance(rng, 2);
        const bool sendMessage = seed < 16 ? ((seed & 2u) != 0) : Chance(rng, 2);
        const uint32_t arg1 = (rng() & 0xffffff00u) | (tickTokens ? 1u : 0u);
        const uint32_t arg2 = (rng() & 0xffffff00u) | (sendMessage ? 1u : 0u);

        const bool hasInv = !(seed < 16 ? (seed == 0) : Chance(rng, 10));
        const bool secondInvNull = Chance(rng, 5);
        const uint32_t dirtyVal = (rng() & 0xffffff00u) | (Chance(rng, 2) ? 1u : 0u);
        const uint8_t initUpdated = Chance(rng, 2) ? 1u : 0u;
        const bool triggerPrune = tickTokens && (seed < 16 ? ((seed & 4u) != 0) : Chance(rng, 2));
        const int32_t tc0 = triggerPrune ? (1001 + static_cast<int32_t>(Pick(rng, 5)))
                                         : (998 + static_cast<int32_t>(Pick(rng, 3)));
        const int32_t tc1 = 100 + static_cast<int32_t>(Pick(rng, 8));
        const uint32_t slotCount = Pick(rng, MoodInvWorld::kMaxTokens + 1);
        const uint32_t preEntries = Pick(rng, 5);
        const bool hasMsgSrv = !Chance(rng, 4);
        const uint32_t simGuid = rng();
        const uint32_t garb = rng();

        MoodInvWorld wA, wB;
        WireMoodInvWorld(wA);
        WireMoodInvWorld(wB);

        auto configure = [&](MoodInvWorld &w) {
            w.hasInventory = hasInv;
            w.secondInventoryNull = secondInvNull;
            w.areTokensDirty = dirtyVal;
            w.tokenCount[0] = tc0;
            w.tokenCount[1] = tc1;
            w.tokenSlotCount = slotCount;
            w.hasMsgServer = hasMsgSrv;
            w.simGuid = simGuid;
            w.garbage = garb;
            w.Person()->mITS.mInventoryMoodUpdated = initUpdated;
            w.trace.reserve(1024);
            w.entriesAtUpdateCall.reserve(32);
        };
        configure(wA);
        configure(wB);

        for (uint32_t i = 0; i < slotCount; ++i) {
            const bool nullSlot = Chance(rng, 8);
            if (nullSlot) {
                wA.tokenPtrs[i] = wB.tokenPtrs[i] = nullptr;
                continue;
            }
            wA.tokenPtrs[i] = reinterpret_cast<cITSInventoryToken *>(&wA.tokens[i]);
            wB.tokenPtrs[i] = reinterpret_cast<cITSInventoryToken *>(&wB.tokens[i]);
            const uint32_t g = rng();
            const uint32_t pc = Chance(rng, 4) ? ((rng() & 0xffff0000u) | static_cast<uint16_t>(11u - Pick(rng, 14)))
                                               : ((rng() & 0xffff0000u) | static_cast<uint16_t>(12u + Pick(rng, 4)));
            const uint16_t f0 = PickOf(rng, kFlagChoices);
            const uint16_t f1 = Chance(rng, 4) ? PickOf(rng, kFlagChoices) : f0;
            wA.tokens[i].guid = wB.tokens[i].guid = g;
            wA.tokens[i].propCount = wB.tokens[i].propCount = pc;
            wA.tokens[i].flags[0] = wB.tokens[i].flags[0] = f0;
            wA.tokens[i].flags[1] = wB.tokens[i].flags[1] = f1;
            for (int p = 0; p < 16; ++p) {
                const int16_t pv = Chance(rng, 2) ? PickOf(rng, kEdgeProps) : static_cast<int16_t>(rng());
                wA.tokens[i].props[p] = wB.tokens[i].props[p] = pv;
            }
            // Force occasional prop10 == prop8 so prune branch triggers AddFlags(4) & PurgeMarkedTokens.
            if (Chance(rng, 3)) wA.tokens[i].props[10] = wB.tokens[i].props[10] = wA.tokens[i].props[8];
        }

        auto runSide = [&](MoodInvWorld &w, auto fn) {
            difftest::AllocationCounter allocs;
            {
                auto *const vec = &w.Person()->mITS.mUnidentified5BC;
                ::new (vec) MoodEntryVector();
                for (uint32_t e = 0; e < preEntries; ++e) {
                    MoodEntry dummy{};
                    dummy.mScore = static_cast<int32_t>(e);
                    vec->push_back(dummy);
                }

                CellScope msgSrvScope(0x10f519c, w.hasMsgServer ? &w.msgSrvBox : nullptr);
                gMIW = &w;
                crtDeletes.Begin();
                fn(w.Person());
                crtDeletes.End();
                gMIW = nullptr;
                if (crtDeletes.Count() != 0)
                    ctx.Fail("UpdateMoodFromInventory seed %u: unexpected %d CRT deletes (must use GZServiceAllocator)",
                             seed, crtDeletes.Count());
                crtDeletes.Release();
                vec->~MoodEntryVector();
            }
            if (allocs.Blocks() != 0)
                ctx.Fail("UpdateMoodFromInventory seed %u: leaked %lld blocks", seed,
                         static_cast<long long>(allocs.Blocks()));
        };

        runSide(wA, [&](OurPerson *p) { orig(p, arg1, arg2); });
        runSide(wB, [&](OurPerson *p) { ours(p, arg1, arg2); });

        ++ctx.cases;
        if (wA.trace != wB.trace)
            ctx.Fail("UpdateMoodFromInventory seed %u: trace mismatch (%zu vs %zu)", seed, wA.trace.size(),
                     wB.trace.size());
        if (wA.invRefs != 1 || wB.invRefs != 1)
            ctx.Fail("UpdateMoodFromInventory seed %u: invRefs leak (%u vs %u)", seed, wA.invRefs, wB.invRefs);
        if (wA.Person()->mITS.mInventoryMoodUpdated != wB.Person()->mITS.mInventoryMoodUpdated)
            ctx.Fail("UpdateMoodFromInventory seed %u: mInventoryMoodUpdated mismatch", seed);
        if (wA.entriesAtUpdateCall.size() != wB.entriesAtUpdateCall.size() ||
            (!wA.entriesAtUpdateCall.empty() &&
             std::memcmp(wA.entriesAtUpdateCall.data(), wB.entriesAtUpdateCall.data(),
                         wA.entriesAtUpdateCall.size() * sizeof(MoodEntry)) != 0))
            ctx.Fail("UpdateMoodFromInventory seed %u: MoodEntry vector differs (%zu vs %zu)", seed,
                     wA.entriesAtUpdateCall.size(), wB.entriesAtUpdateCall.size());
    }
}

// ============================================================================
// 6. cTSPerson::OnRunFinished (slot 343, 0x51e320)
// ============================================================================

struct OnRunWorld;
OnRunWorld *gORW = nullptr;

struct OnRunWorld {
    alignas(16) uint8_t personBuf[sizeof(cTSPerson)];
    void *primaryVt[368] = {};
    void *itsVt[172] = {};
    void *motivesVt[18] = {};

    struct Box {
        void **vt;
    };
    Box motivesBox{motivesVt};
    cTSLearnedBehaviors dummyLearned{};

    static constexpr uint32_t kMaxIncs = 4;
    MotiveInc incs[kMaxIncs];
    float motiveTargets[kMaxIncs] = {};
    uint32_t incCount = 0;

    uint32_t pd1dFirst = 0;
    uint32_t pd1dSecond = 0;
    uint32_t pd1dCalls = 0;
    uint32_t pd1b = 0;
    uint32_t pd01 = 0;
    uint32_t garbage = 0;

    std::vector<uint32_t> trace;

    OnRunWorld() { std::memset(personBuf, 0, sizeof(personBuf)); }
    OurPerson *Person() { return reinterpret_cast<OurPerson *>(personBuf); }
};

void __fastcall OrwUpdateClose(void *, void *) { difftest::NotCounted nc; gORW->trace.push_back(0x1167u); }
void __fastcall OrwUpdateVisible(void *, void *) { difftest::NotCounted nc; gORW->trace.push_back(0x1168u); }
void __fastcall OrwNotifyWantFear(void *, void *) { difftest::NotCounted nc; gORW->trace.push_back(0x116du); }
uint32_t __fastcall OrwGetPersonData(void *, void *, uint32_t field, uint32_t flag)
{
    difftest::NotCounted nc;
    gORW->trace.push_back(0x200au);
    gORW->trace.push_back(field);
    gORW->trace.push_back(flag);
    if (field == 0x1du) {
        const uint32_t val = gORW->pd1dCalls++ == 0 ? gORW->pd1dFirst : gORW->pd1dSecond;
        return val;
    }
    if (field == 0x1bu) return gORW->pd1b;
    if (field == 1u) return gORW->pd01;
    return 0u;
}
void __fastcall OrwSetPersonData(void *, void *, uint32_t field, uint32_t value, uint32_t flag)
{
    difftest::NotCounted nc;
    gORW->trace.push_back(0x200bu);
    gORW->trace.push_back(field);
    gORW->trace.push_back(value);
    gORW->trace.push_back(flag);
}
void *__fastcall OrwGetAutonomyScoreTable(void *, void *, uint32_t motive)
{
    difftest::NotCounted nc;
    gORW->trace.push_back(0x200fu);
    gORW->trace.push_back(motive);
    const uint32_t slot = static_cast<uint32_t>(motive) % OnRunWorld::kMaxIncs;
    return &gORW->motiveTargets[slot];
}
void __fastcall OrwMotivesUpdate(void *, void *) { difftest::NotCounted nc; gORW->trace.push_back(0x3004u); }

void __fastcall StandUpdateMoodFromInventory(cTSPerson *self, void *, uint32_t tickTokens, uint32_t sendMsg)
{
    difftest::NotCounted nc;
    gORW->trace.push_back(0x523970u);
    gORW->trace.push_back(self == gORW->Person() ? 1u : 0u);
    gORW->trace.push_back(tickTokens & 0xffu);
    gORW->trace.push_back(sendMsg & 0xffu);
}
void __fastcall StandTickTargetCooldown(cTSLearnedBehaviors *self, void *)
{
    difftest::NotCounted nc;
    gORW->trace.push_back(0x55d360u);
    gORW->trace.push_back(self == &gORW->dummyLearned ? 1u : 0u);
}
void __fastcall StandRecordPersonAction(ActionStatsTracker *self, void *, ifaces::cITSPerson *person)
{
    difftest::NotCounted nc;
    gORW->trace.push_back(0x5275c0u);
    gORW->trace.push_back(self == &ActionStats() ? 1u : 0u);
    gORW->trace.push_back(reinterpret_cast<void *>(person) == static_cast<void *>(&gORW->Person()->mITS) ? 1u : 0u);
}

void WireOnRunWorld(OnRunWorld &w)
{
    w.primaryVt[359] = reinterpret_cast<void *>(&OrwUpdateClose);
    w.primaryVt[360] = reinterpret_cast<void *>(&OrwUpdateVisible);
    w.primaryVt[365] = reinterpret_cast<void *>(&OrwNotifyWantFear);
    w.itsVt[10] = reinterpret_cast<void *>(&OrwGetPersonData);
    w.itsVt[11] = reinterpret_cast<void *>(&OrwSetPersonData);
    w.itsVt[15] = reinterpret_cast<void *>(&OrwGetAutonomyScoreTable);
    w.motivesVt[4] = reinterpret_cast<void *>(&OrwMotivesUpdate);

    void *const pvt = w.primaryVt;
    std::memcpy(w.personBuf, &pvt, sizeof(pvt));
    void *const ivt = w.itsVt;
    std::memcpy(w.personBuf + offsetof(cTSPerson, mITS), &ivt, sizeof(ivt));
    RawPointer(w.Person()->mITS.mMotives) = reinterpret_cast<ifaces::cITSMotives *>(&w.motivesBox);
    RawPointer(w.Person()->mITS.mLearnedBehaviors) = &w.dummyLearned;
}

DIFF_TEST(TSPerson7_OnRunFinished, 0x51e320)
{
    ImageBytesScope<sizeof(ActionStatsTracker)> statsGuard(0x10dacc0);
    shape::StandIn standMood(0x523970, &cTSPerson::UpdateMoodFromInventory, &StandUpdateMoodFromInventory);
    shape::StandIn standCooldown(0x55d360, &cTSLearnedBehaviors::TickTargetCooldown, &StandTickTargetCooldown);
    shape::StandIn standRecord(0x5275c0, &ActionStatsTracker::RecordPersonAction, &StandRecordPersonAction);

    const auto orig = ctx.Original<void(__thiscall *)(void *, int32_t, uint32_t)>(0x51e320);

    static constexpr int16_t kPd1dChoices[] = {-32768, -1, 0, 1, 2, 3, 32767};
    static constexpr uint16_t kPd1bChoices[] = {0u, 1u, 0xfffeu, 0xffffu};
    static constexpr float kQNaN = std::numeric_limits<float>::quiet_NaN();
    static constexpr float kInf = std::numeric_limits<float>::infinity();
    static constexpr float kRates[] = {-10.0f, -2.5f, -0.5f, -0.0f, 0.0f, 0.5f, 2.5f, 10.0f, kQNaN, -kInf, kInf};
    static constexpr float kVals[] = {-5.0f, 0.0f, 2.5f, 5.0f, 10.0f, kQNaN};

    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed ^ 0x51e320u);

        const uint8_t succeededByte = (seed < 16 && (seed & 1u) == 0) ? 0u : (Chance(rng, 5) ? 0u : 1u);
        const uint32_t succeeded = (rng() & 0xffffff00u) | succeededByte;

        const int32_t lastTick = Chance(rng, 8) ? 0x7fffffd0 : static_cast<int32_t>(Pick(rng, 1000)) - 200;
        const int32_t deltaChoices[] = {58, 59, 60, 61, 120};
        const int32_t tick = static_cast<int32_t>(static_cast<uint32_t>(lastTick) +
                                                  static_cast<uint32_t>(PickOf(rng, deltaChoices)));

        const uint32_t pd1dFirst = (rng() & 0xffff0000u) | static_cast<uint16_t>(PickOf(rng, kPd1dChoices));
        const uint32_t pd1dSecond = (rng() & 0xffff0000u) | static_cast<uint16_t>(PickOf(rng, kPd1dChoices));
        const uint32_t pd1b = (rng() & 0xffff0000u) | PickOf(rng, kPd1bChoices);
        const uint32_t pd01 = (rng() & 0xffff0000u) | (Chance(rng, 2) ? 0u : static_cast<uint16_t>(1u + Pick(rng, 5)));
        const uint8_t statsEnabled = Chance(rng, 2) ? 1u : 0u;
        const uint8_t initialized = Chance(rng, 4) ? 0u : 1u;
        const uint16_t pdB0 = static_cast<uint16_t>(Pick(rng, 4));
        const uint16_t pdB2 = static_cast<uint16_t>(Pick(rng, 4));
        const uint16_t mirB0 = Chance(rng, 2) ? pdB0 : static_cast<uint16_t>(pdB0 ^ 1u);
        const uint16_t mirB2 = Chance(rng, 2) ? pdB2 : static_cast<uint16_t>(pdB2 ^ 2u);
        const uint32_t incCount = Pick(rng, OnRunWorld::kMaxIncs + 1);
        const uint8_t initDirty = Chance(rng, 2) ? 0u : 1u;

        OnRunWorld wA, wB;
        WireOnRunWorld(wA);
        WireOnRunWorld(wB);

        auto configure = [&](OnRunWorld &w) {
            w.pd1dFirst = pd1dFirst;
            w.pd1dSecond = pd1dSecond;
            w.pd1b = pd1b;
            w.pd01 = pd01;
            w.incCount = incCount;
            w.Person()->mInitialized = initialized;
            w.Person()->mITS.mVisibleDirty = initDirty;
            w.Person()->mITS.mLastMotiveUpdateTick = lastTick;
            w.Person()->mITS.mPersonData[cTSPersonITS::kPersonInfluenceLevel] = pdB0;
            w.Person()->mITS.mPersonData[cTSPersonITS::kPersonInfluence] = pdB2;
            w.Person()->mITS.mKnownInfluenceLevel = mirB0;
            w.Person()->mITS.mKnownInfluence = mirB2;
            w.Person()->mITS.mMotiveIncs.mFirst = w.incs;
            w.Person()->mITS.mMotiveIncs.mLast = w.incs + incCount;
            w.Person()->mITS.mMotiveIncs.mEnd = w.incs + incCount;
            w.trace.reserve(256);
        };
        configure(wA);
        configure(wB);

        for (uint32_t i = 0; i < incCount; ++i) {
            const int16_t mot = Chance(rng, 4) ? static_cast<int16_t>(-1 - static_cast<int32_t>(i))
                                               : static_cast<int16_t>(i);
            const float rate = PickOf(rng, kRates);
            const float target = PickOf(rng, kVals);
            const float cur = PickOf(rng, kVals);
            wA.incs[i].mMotive = wB.incs[i].mMotive = mot;
            wA.incs[i].mRate = wB.incs[i].mRate = rate;
            wA.incs[i].mTarget = wB.incs[i].mTarget = target;
            wA.motiveTargets[i] = wB.motiveTargets[i] = cur;
        }

        ActionStats().mEnabled = statsEnabled;
        gORW = &wA;
        orig(wA.Person(), tick, succeeded);
        gORW = &wB;
        wB.Person()->cTSPerson::OnRunFinished(static_cast<uint32_t>(tick), succeeded);
        gORW = nullptr;

        ++ctx.cases;
        if (wA.trace != wB.trace)
            ctx.Fail("OnRunFinished seed %u: trace mismatch (%zu vs %zu)", seed, wA.trace.size(), wB.trace.size());
        if (wA.Person()->mITS.mVisibleDirty != wB.Person()->mITS.mVisibleDirty ||
            wA.Person()->mITS.mLastMotiveUpdateTick != wB.Person()->mITS.mLastMotiveUpdateTick ||
            wA.Person()->mITS.mKnownInfluenceLevel != wB.Person()->mITS.mKnownInfluenceLevel ||
            wA.Person()->mITS.mKnownInfluence != wB.Person()->mITS.mKnownInfluence)
            ctx.Fail("OnRunFinished seed %u: person fields differ", seed);
        for (uint32_t i = 0; i < OnRunWorld::kMaxIncs; ++i) {
            if (std::bit_cast<uint32_t>(wA.motiveTargets[i]) != std::bit_cast<uint32_t>(wB.motiveTargets[i]))
                ctx.Fail("OnRunFinished seed %u: motiveTarget[%u] differs (%g vs %g)", seed, i, wA.motiveTargets[i],
                         wB.motiveTargets[i]);
        }
    }
}

} // namespace
