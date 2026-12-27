// Differential tests for cTSPerson slice 6 (lane 261221l, src/ts/cTSPersonSlice6.cpp + src/simantics/cEdithObjectModule.cpp):
//   - 0x50e8f0 MakeMoodEntryHeap
//   - 0x50f340 PopMoodEntryHeapHole
//   - 0x510530 PartialSortCopyMoodEntries
//   - 0x5200d0 cTSPerson::UpdateMoodFromEntries
//   - 0x526240 ActionStatsRecord::ActionStatsRecord (ConstructActionStatsRecord)
//   - 0x522e40 cTSPerson::UpdateClosePeople (slot 359)
//   - 0x523fe0 cTSPerson::UpdateVisiblePeople (slot 360)
//   - 0x55d360 cTSLearnedBehaviors::TickTargetCooldown
//   - 0x4283e0 cEdithObjectModule::GetPersons (slot 45)
//
// Narrowing (docs/verification.md):
//   - 0x5200d0: at least one MoodEntry has a nonzero score when non-empty (avoids 0/0 NaN -> int UB), and totalBonus != -500.
//   - 0x526240: TSGlobals() and its object def table are present; when selector != null, selector->GetMaster() != null, and when
//     entry != null, entry->GetNameString() != null (unchecked in the original).
//   - 0x522e40: when self is available, GetObjectModule() and GetPersons() are non-null, CachedWorldDB() is non-null, and every
//     person face in the list is non-null with a non-null GetSimObject() (unchecked in original). Slot 363's third argument is
//     masked to its low byte because 0x523038 sets only byte [ebp-0x30] and pushes a dword with uninitialised upper bytes while
//     OnClosePeopleChanged (0x51d6f0) reads only the low byte.
//   - 0x523fe0: when self is available, GetObjectModule(), GetPersons(), GetFixedPosition(), and GetSimObject() are non-null
//     (unchecked in original); facing notch in 0..7. Slot 364's third argument is masked to its low byte for the same reason
//     (0x5242a2 / 0x51e670).
//   - 0x55d360: when QueryInterface(0x9b25d761) succeeds, GetDataTables() is non-null (unchecked in original) and table 7
//     entries hold kInt values (as written by SetInt).
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "ts_person_slice3_world.h"
#include "ts_services_fixture.h"

#include "rz/cRZString.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSTreeTable.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSPerson.h"
#include "world/WorldService.h"

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

using namespace personworld;
using namespace personslice3;
using tsworld::Rel;
using tsworld::World;

namespace {

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }
template <typename T, size_t N> T PickOf(std::mt19937 &rng, const T (&values)[N])
{
    return values[Pick(rng, static_cast<uint32_t>(N))];
}

MoodEntry MakeRandomMoodEntry(std::mt19937 &rng)
{
    static constexpr int32_t kSpecialScores[] = {-100, -50, -10, -1, 0, 1, 10, 50, 100, 0x7fff, -0x8000};
    MoodEntry e;
    e.mUnidentified00 = rng();
    e.mUnidentified04 = rng();
    e.mUnidentified08 = rng();
    e.mScore = Chance(rng, 2) ? PickOf(rng, kSpecialScores) : static_cast<int32_t>(Pick(rng, 201)) - 100;
    e.mBonus = static_cast<int32_t>(Pick(rng, 101)) - 50;
    e.mUnidentified14 = rng();
    e.mMask = rng();
    return e;
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }

// ---- 1-3: MoodEntry heap & partial_sort_copy helpers ----

DIFF_TEST(TSPerson6_MakeMoodEntryHeap, 0x50e8f0)
{
    const auto orig = ctx.Original<void(__cdecl *)(MoodEntry *, MoodEntry *, int32_t)>(0x50e8f0);
    static constexpr int32_t kSigns[] = {-1, 1, 0, 2, -3, 0x7fffffff, static_cast<int32_t>(0x80000000u)};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed ^ 0x50e8f0u);
        const uint32_t count = seed < 20 ? seed : Pick(rng, 20);
        const int32_t sign = PickOf(rng, kSigns);
        std::vector<MoodEntry> a(count), b(count);
        for (uint32_t i = 0; i < count; ++i) a[i] = b[i] = MakeRandomMoodEntry(rng);
        // Include duplicate scores to exercise equal-key tie breaking.
        if (count >= 3 && Chance(rng, 3)) {
            const int32_t dup = a[0].mScore;
            for (uint32_t i = 1; i < count; ++i)
                if (Chance(rng, 2)) a[i].mScore = b[i].mScore = dup;
        }

        orig(a.data(), a.data() + count, sign);
        MakeMoodEntryHeap(b.data(), b.data() + count, sign);
        ++ctx.cases;
        if (count > 0 && std::memcmp(a.data(), b.data(), count * sizeof(MoodEntry)) != 0)
            ctx.Fail("MakeMoodEntryHeap seed %u (count=%u sign=%d) differs", seed, count, sign);
    }
}

DIFF_TEST(TSPerson6_PopMoodEntryHeapHole, 0x50f340)
{
    const auto orig = ctx.Original<void(__cdecl *)(MoodEntry *, int32_t, int32_t, const MoodEntry *, int32_t)>(0x50f340);
    static constexpr int32_t kSigns[] = {-1, 1, 0, 2, -2, 0x7fffffff, static_cast<int32_t>(0x80000000u)};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed ^ 0x50f340u);
        const int32_t bottom = 1 + static_cast<int32_t>(Pick(rng, 18));
        const int32_t hole = static_cast<int32_t>(Pick(rng, static_cast<uint32_t>(bottom)));
        const int32_t sign = PickOf(rng, kSigns);
        std::vector<MoodEntry> a(static_cast<size_t>(bottom)), b(static_cast<size_t>(bottom));
        for (int32_t i = 0; i < bottom; ++i) a[i] = b[i] = MakeRandomMoodEntry(rng);
        MakeMoodEntryHeap(a.data(), a.data() + bottom, sign);
        std::memcpy(b.data(), a.data(), static_cast<size_t>(bottom) * sizeof(MoodEntry));
        MoodEntry val = MakeRandomMoodEntry(rng);
        if (Chance(rng, 3)) val.mScore = a[0].mScore;

        orig(a.data(), hole, bottom, &val, sign);
        PopMoodEntryHeapHole(b.data(), hole, bottom, &val, sign);
        ++ctx.cases;
        if (std::memcmp(a.data(), b.data(), static_cast<size_t>(bottom) * sizeof(MoodEntry)) != 0)
            ctx.Fail("PopMoodEntryHeapHole seed %u (hole=%d bottom=%d sign=%d) differs", seed, hole, bottom, sign);
    }
}

DIFF_TEST(TSPerson6_PartialSortCopyMoodEntries, 0x510530)
{
    const auto orig = ctx.Original<MoodEntry **(__cdecl *)(MoodEntry **, const MoodEntry *, const MoodEntry *, MoodEntry *,
                                                           MoodEntry *, int32_t)>(0x510530);
    static constexpr int32_t kSigns[] = {-1, 1, 0, 3, -5};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed ^ 0x510530u);
        const uint32_t srcCount = Pick(rng, 16);
        const uint32_t dstCount = Pick(rng, 10);
        const int32_t sign = PickOf(rng, kSigns);
        std::vector<MoodEntry> src(srcCount);
        for (uint32_t i = 0; i < srcCount; ++i) src[i] = MakeRandomMoodEntry(rng);
        if (srcCount >= 3 && Chance(rng, 3)) {
            const int32_t dup = src[0].mScore;
            for (uint32_t i = 1; i < srcCount; ++i)
                if (Chance(rng, 2)) src[i].mScore = dup;
        }
        std::vector<MoodEntry> dstA(dstCount + 2), dstB(dstCount + 2);
        for (uint32_t i = 0; i < dstCount + 2; ++i) dstA[i] = dstB[i] = MakeRandomMoodEntry(rng);

        MoodEntry *outA = nullptr;
        MoodEntry *outB = nullptr;
        MoodEntry **retA = orig(&outA, src.data(), src.data() + srcCount, dstA.data(), dstA.data() + dstCount, sign);
        MoodEntry **retB =
            PartialSortCopyMoodEntries(&outB, src.data(), src.data() + srcCount, dstB.data(), dstB.data() + dstCount, sign);
        ++ctx.cases;
        if (retA != &outA || retB != &outB) ctx.Fail("PartialSortCopyMoodEntries seed %u: wrong return ptr", seed);
        if ((outA - dstA.data()) != (outB - dstB.data()))
            ctx.Fail("PartialSortCopyMoodEntries seed %u: end offset %td / %td", seed, outA - dstA.data(), outB - dstB.data());
        if (std::memcmp(dstA.data(), dstB.data(), (dstCount + 2) * sizeof(MoodEntry)) != 0)
            ctx.Fail("PartialSortCopyMoodEntries seed %u (src=%u dst=%u sign=%d): buffer differs", seed, srcCount, dstCount, sign);
    }
}

// ---- 4: cTSPerson::UpdateMoodFromEntries (0x5200d0) ----

DIFF_TEST(TSPerson6_UpdateMoodFromEntries, 0x5200d0)
{
    svcfx::AllocatorScope allocator;
    Statics statics(ctx);
    InstallVtables();
    InstallSlice2Vtables();
    InstallSlice3Vtables();
    PointerCellsScope pointerCells;

    const auto orig = ctx.Original<void(__thiscall *)(void *)>(0x5200d0);
    constexpr size_t kMoodVecAt = kSub + 0x5bc;
    shape::DeleteRecorder crtDeletes;

    // Warm first-call allocator paths and pre-reserve gTrace before counting blocks.
    {
        MoodEntryVector warm(3);
    }
    tsworld::gTrace.reserve(1024);

    static World a, b;
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rngSeed(seed ^ 0x5200d0u);
        const uint32_t entryCount = seed < 12 ? (seed % 6) : Pick(rngSeed, 10);
        std::vector<MoodEntry> entries(entryCount);
        for (uint32_t i = 0; i < entryCount; ++i) entries[i] = MakeRandomMoodEntry(rngSeed);
        if (entryCount > 0) {
            if (Chance(rngSeed, 5)) {
                for (auto &e : entries) e.mScore = std::abs(e.mScore) + 1; // all positive
            } else if (Chance(rngSeed, 5)) {
                for (auto &e : entries) e.mScore = -(std::abs(e.mScore) + 1); // all negative
            } else {
                // Ensure at least one nonzero score so denom > 0 (valid game state).
                bool any = false;
                for (const auto &e : entries) any = any || (e.mScore != 0);
                if (!any) entries[0].mScore = Chance(rngSeed, 2) ? 15 : -15;
            }
        }
        // Vary Person Data 0x2e mask across 0, positive, and negative (bit 15 set -> sign-extended!).
        static constexpr uint16_t kMasks[] = {0, 1, 2, 0x00ff, 0x0f0f, 0x8000, 0x8001, 0xffff};
        const uint16_t mask16 = Chance(rngSeed, 2) ? PickOf(rngSeed, kMasks) : static_cast<uint16_t>(rngSeed());
        const uint32_t maskHigh = rngSeed() & 0xffff0000u;

        // Ensure totalBonus != -500.0f.
        {
            const uint32_t mask32 = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(mask16)));
            float sum = 0.0f;
            for (const auto &e : entries) {
                float bn = static_cast<float>(e.mBonus);
                if ((e.mMask & mask32) != 0) bn += bn;
                sum += bn;
            }
            if (std::fabs(sum + 500.0f) < 1.0f && !entries.empty()) entries[0].mBonus += 10;
        }

        // Plant entries into the person's mUnidentified5BC vector in each World copy.
        auto prepare = [&](World &w, uint32_t s) {
            BuildSlice3(w, s);
            gAnswer[kPersonFake][10] = maskHigh | mask16;
            // Point the raw vector triple at our entries buffer (UpdateMoodFromEntries only reads [begin, end)).
            const uint32_t firstAddr = entryCount ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entries.data())) : 0u;
            const uint32_t endAddr = entryCount ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entries.data() + entryCount)) : 0u;
            w.Put<uint32_t>(kMoodVecAt + 0, firstAddr);
            w.Put<uint32_t>(kMoodVecAt + 4, endAddr);
            w.Put<uint32_t>(kMoodVecAt + 8, endAddr);
        };

        auto runSide = [&](World &w, auto fn) {
            auto call = [&](World &ww) {
                difftest::AllocationCounter allocs;
                crtDeletes.Begin();
                fn(ww);
                crtDeletes.End();
                if (crtDeletes.Count() != 0)
                    ctx.Fail("UpdateMoodFromEntries seed %u: unexpected %d CRT deletes (must use GZServiceAllocator)", seed,
                             crtDeletes.Count());
                crtDeletes.Release();
                if (allocs.Blocks() != 0)
                    ctx.Fail("UpdateMoodFromEntries seed %u: leaked %lld blocks", seed, static_cast<long long>(allocs.Blocks()));
                return 0u;
            };
            return tsworld::Run(w, seed, prepare, call);
        };

        const tsworld::Outcome oa = runSide(a, [&](World &ww) { orig(ww.At(0)); });
        const tsworld::Outcome ob = runSide(b, [&](World &ww) { reinterpret_cast<OurPerson *>(ww.At(0))->UpdateMoodFromEntries(); });
        ++ctx.cases;
        if (!(oa == ob)) {
            ctx.Fail("UpdateMoodFromEntries seed %u (entries=%u mask=0x%04x): trace %zu/%zu, changes %zu/%zu", seed, entryCount,
                     mask16, oa.trace.size(), ob.trace.size(), oa.changes.size(), ob.changes.size());
        }
    }
}

// ---- 5: ActionStatsRecord::ActionStatsRecord (0x526240) ----

struct StatsTestState {
    std::vector<uint32_t> trace;
    bool hasSelector = false;
    bool hasTreeTable = false;
    bool hasEntry = false;
    std::string catalogName;
    std::string entryNameText;
    cRZString entryNameObj;
};

StatsTestState *gStats = nullptr;

struct FakeEntryString : cIGZString {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void FromChar(const char *, uint32_t) override {}
    void FromChar(const char *) override {}
    const char *ToChar() const override { return gStats->entryNameText.c_str(); }
    const char *Data() const override
    {
        difftest::NotCounted nc;
        gStats->trace.push_back(0x6006u);
        return gStats->entryNameText.c_str();
    }
    uint32_t Strlen() const override
    {
        difftest::NotCounted nc;
        gStats->trace.push_back(0x6007u);
        return static_cast<uint32_t>(gStats->entryNameText.size());
    }
    bool IsEmpty() const override { return gStats->entryNameText.empty(); }
    bool IsEqual(const char *, uint32_t, bool) const override { return false; }
    bool IsEqual(const char *, bool) const override { return false; }
    bool IsEqual(const cIGZString &, bool) const override { return false; }
    bool IsEqual(const cIGZString *, bool) const override { return false; }
    int32_t CompareTo(const char *, uint32_t, bool) const override { return 0; }
    int32_t CompareTo(const char *, bool) const override { return 0; }
    int32_t CompareTo(const cIGZString &, bool) const override { return 0; }
    cIGZString &operator=(const cIGZString &) override { return *this; }
    void Copy(const cIGZString &) override {}
    void Resize(uint32_t) override {}
    cIGZString *Append(const cIGZString &) override { return this; }
    cIGZString *Append(const char *, uint32_t) override { return this; }
    cIGZString *Append(const char *) override { return this; }
    cIGZString *Insert(uint32_t, const cIGZString &) override { return this; }
    cIGZString *Insert(uint32_t, const char *, uint32_t) override { return this; }
    cIGZString *Replace(uint32_t, const cIGZString &) override { return this; }
    cIGZString *Replace(uint32_t, const char *, uint32_t) override { return this; }
    cIGZString *Erase(uint32_t, uint32_t) override { return this; }
    int32_t Find(const cIGZString &, uint32_t, bool) const override { return -1; }
    int32_t Find(const char *, uint32_t, bool) const override { return -1; }
    int32_t RFind(const cIGZString &, uint32_t, bool) const override { return -1; }
    int32_t RFind(const char *, uint32_t, bool) const override { return -1; }
    cIGZString *Sprintf(const char *, ...) override { return this; }
    cIGZString *SprintfVaList(const char *, va_list) override { return this; }
};

void *gStatsGlobalsVt[32] = {};
void *gStatsDefTableVt[32] = {};
void *gStatsSelectorVt[64] = {};
void *gStatsMasterVt[64] = {};
void *gStatsTreeTableVt[32] = {};
void *gStatsEntryVt[100] = {};

struct FakeBox {
    void **vt;
};
FakeBox gStatsGlobals{gStatsGlobalsVt};
FakeBox gStatsDefTable{gStatsDefTableVt};
FakeBox gStatsSelector{gStatsSelectorVt};
FakeBox gStatsMaster{gStatsMasterVt};
FakeBox gStatsTreeTable{gStatsTreeTableVt};
FakeBox gStatsEntry{gStatsEntryVt};
FakeEntryString gStatsEntryString;

void *__fastcall StatsGetDefTable(void *, void *)
{
    difftest::NotCounted nc;
    gStats->trace.push_back(0x1024u);
    return &gStatsDefTable;
}
void *__fastcall StatsFindRecord(void *, void *, uint32_t guid)
{
    difftest::NotCounted nc;
    gStats->trace.push_back(0x2014u);
    gStats->trace.push_back(guid);
    return gStats->hasSelector ? &gStatsSelector : nullptr;
}
void *__fastcall StatsGetMaster(void *, void *)
{
    difftest::NotCounted nc;
    gStats->trace.push_back(0x3027u);
    return &gStatsMaster;
}
uint32_t __fastcall StatsCopyCatalogName(void *, void *, cRZString *out)
{
    {
        difftest::NotCounted nc;
        gStats->trace.push_back(0x3049u);
    }
    out->mString = gStats->catalogName;
    return 1;
}
void *__fastcall StatsGetTreeTable(void *, void *, uint32_t notify)
{
    difftest::NotCounted nc;
    gStats->trace.push_back(0x3029u);
    gStats->trace.push_back(notify & 0xffu);
    return gStats->hasTreeTable ? &gStatsTreeTable : nullptr;
}
void *__fastcall StatsFindEntryByIndex(void *, void *, uint32_t index)
{
    difftest::NotCounted nc;
    gStats->trace.push_back(0x4013u);
    gStats->trace.push_back(index);
    return gStats->hasEntry ? &gStatsEntry : nullptr;
}
void *__fastcall StatsGetNameString(void *, void *)
{
    difftest::NotCounted nc;
    gStats->trace.push_back(0x5090u);
    return &gStatsEntryString;
}

DIFF_TEST(TSPerson6_ConstructActionStatsRecord, 0x526240)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::DeleteRecorder deletes;

    gStatsGlobalsVt[24] = reinterpret_cast<void *>(&StatsGetDefTable);
    gStatsDefTableVt[14] = reinterpret_cast<void *>(&StatsFindRecord);
    gStatsSelectorVt[27] = reinterpret_cast<void *>(&StatsGetMaster);
    gStatsSelectorVt[29] = reinterpret_cast<void *>(&StatsGetTreeTable);
    gStatsMasterVt[49] = reinterpret_cast<void *>(&StatsCopyCatalogName);
    gStatsTreeTableVt[13] = reinterpret_cast<void *>(&StatsFindEntryByIndex);
    gStatsEntryVt[90] = reinterpret_cast<void *>(&StatsGetNameString);

    auto *const globalsCell = ctx.image.At<void *>(0x10cc288);
    void *const savedGlobals = *globalsCell;
    *globalsCell = &gStatsGlobals;

    const auto orig = ctx.Original<void *(__thiscall *)(void *, const ActionStatsSource *)>(0x526240);
    static constexpr const char *kNames[] = {"", "A", "Chair", "FifteenChars123", "SixteenChars1234",
                                             "A much longer catalog or interaction name exceeding SSO capacity"};

    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed ^ 0x526240u);
        ActionStatsSource src{};
        src.mUnidentified00 = rng();
        src.mUnidentified04 = rng();
        src.mObjectGuid = rng();
        src.mUnidentified0C = rng();
        src.mInteractionIndex = rng();

        StatsTestState stA, stB;
        stA.hasSelector = stB.hasSelector = !Chance(rng, 4);
        stA.hasTreeTable = stB.hasTreeTable = !Chance(rng, 4);
        stA.hasEntry = stB.hasEntry = !Chance(rng, 4);
        stA.catalogName = stB.catalogName = PickOf(rng, kNames);
        stA.entryNameText = stB.entryNameText = PickOf(rng, kNames);
        stA.trace.reserve(32);
        stB.trace.reserve(32);

        alignas(ActionStatsRecord) uint8_t bufA[sizeof(ActionStatsRecord)];
        alignas(ActionStatsRecord) uint8_t bufB[sizeof(ActionStatsRecord)];
        std::memset(bufA, 0xcc, sizeof(bufA));
        std::memset(bufB, 0xcc, sizeof(bufB));

        difftest::AllocationCounter allocs;
        gStats = &stA;
        void *retA = orig(bufA, &src);
        gStats = &stB;
        void *retB = (seed & 1) ? cTSPersonHookAdapters::ConstructActionStatsRecord(bufB, nullptr, &src)
                                : ::new (bufB) ActionStatsRecord(&src);
        gStats = nullptr;

        auto *recA = reinterpret_cast<ActionStatsRecord *>(bufA);
        auto *recB = reinterpret_cast<ActionStatsRecord *>(bufB);

        ++ctx.cases;
        if (retA != bufA || retB != bufB) ctx.Fail("ConstructActionStatsRecord seed %u: return ptr mismatch", seed);
        if (stA.trace != stB.trace) ctx.Fail("ConstructActionStatsRecord seed %u: trace mismatch", seed);
        if (recA->mObjectGuid != recB->mObjectGuid || recA->mInteractionIndex != recB->mInteractionIndex)
            ctx.Fail("ConstructActionStatsRecord seed %u: guid/index mismatch", seed);
        if (recA->mObjectName.mString != recB->mObjectName.mString || recA->mObjectName.mRefCount != 0 ||
            recB->mObjectName.mRefCount != 0)
            ctx.Fail("ConstructActionStatsRecord seed %u: mObjectName mismatch (%s vs %s)", seed,
                     recA->mObjectName.mString.c_str(), recB->mObjectName.mString.c_str());
        if (recA->mInteractionName.mString != recB->mInteractionName.mString || recA->mInteractionName.mRefCount != 0 ||
            recB->mInteractionName.mRefCount != 0)
            ctx.Fail("ConstructActionStatsRecord seed %u: mInteractionName mismatch (%s vs %s)", seed,
                     recA->mInteractionName.mString.c_str(), recB->mInteractionName.mString.c_str());
        if (!recA->mSamples.empty() || !recB->mSamples.empty())
            ctx.Fail("ConstructActionStatsRecord seed %u: mSamples not empty", seed);
        if (recA->mObjectName.VTableWordForBuilders() != cRZString::GameVTable() ||
            recB->mObjectName.VTableWordForBuilders() != cRZString::OwnVTable())
            ctx.Fail("ConstructActionStatsRecord seed %u: mObjectName vtable mismatch", seed);
        if (recA->mInteractionName.VTableWordForBuilders() != cRZString::GameVTable() ||
            recB->mInteractionName.VTableWordForBuilders() != cRZString::OwnVTable())
            ctx.Fail("ConstructActionStatsRecord seed %u: mInteractionName vtable mismatch", seed);

        recA->~ActionStatsRecord();
        recB->~ActionStatsRecord();
        if (allocs.Blocks() != 0)
            ctx.Fail("ConstructActionStatsRecord seed %u: leaked %lld blocks", seed, static_cast<long long>(allocs.Blocks()));
    }

    *globalsCell = savedGlobals;
}

// ---- 6 & 7: UpdateClosePeople (0x522e40) and UpdateVisiblePeople (0x523fe0) ----

struct PeopleWorld {
    // Self person object (cTSPerson layout: +0 primary, +0x2f0 cITSPerson).
    alignas(16) uint8_t personBuf[sizeof(cTSPerson)];
    // ObjectModule + person faces + their sim objects.
    void *primaryVt[368] = {};
    void *itsVt[172] = {};
    void *moduleVt[64] = {};
    void *otherFaceVt[16] = {};
    void *otherSimVt[200] = {};
    void *worldDbVt[104] = {};
    void *frameworkVt[16] = {};

    static constexpr uint32_t kMaxOthers = 6;
    struct FakeObj {
        void **vt;
        uint32_t index;
    };
    FakeObj moduleObj{moduleVt, 0};
    FakeObj worldDbObj{worldDbVt, 0};
    FakeObj frameworkObj{frameworkVt, 0};
    FakeObj otherFaces[kMaxOthers];
    FakeObj otherSims[kMaxOthers];
    ifaces::cITSPerson *personPtrs[kMaxOthers + 1] = {};
    cEdithObjectModule::PersonFaceList personList{};

    // Configurable state per seed.
    uint32_t selfAvailable = 1;
    int16_t selfLevel = 0;
    int32_t selfPos[2] = {0, 0};
    uint16_t selfFacing = 0;
    float wallHeight = 3.0f;
    uint32_t worldDbRefs = 1;
    uint32_t otherCount = 0;
    int16_t otherId[kMaxOthers] = {};
    uint32_t otherAvailable[kMaxOthers] = {};
    int16_t otherLevel[kMaxOthers] = {};
    float otherDist[kMaxOthers] = {};
    int32_t otherPos[kMaxOthers][2] = {};
    bool includeSelf = false;
    uint32_t selfSlotInList = 0;
    uint32_t garbage = 0;

    std::vector<uint32_t> trace;

    PeopleWorld()
    {
        std::memset(personBuf, 0, sizeof(personBuf));
        for (uint32_t i = 0; i < kMaxOthers; ++i) {
            otherFaces[i] = {otherFaceVt, i};
            otherSims[i] = {otherSimVt, i};
        }
    }

    OurPerson *Person() { return reinterpret_cast<OurPerson *>(personBuf); }
};

PeopleWorld *gPW = nullptr;

uint32_t __fastcall PwSelfIsAvailable(void *, void *)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x1001u);
    return (gPW->garbage & 0xffffff00u) | gPW->selfAvailable;
}
void *__fastcall PwSelfGetObjectModule(void *, void *)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x1063u);
    return &gPW->moduleObj;
}
uint32_t __fastcall PwSelfGetCategory(void *, void *)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x1036u);
    return (gPW->garbage & 0xffff0000u) | static_cast<uint16_t>(gPW->selfLevel);
}
void *__fastcall PwSelfGetFixedPos(void *, void *)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x1033u);
    return gPW->selfPos;
}
uint32_t __fastcall PwSelfGetAttribute(void *, void *, uint32_t idx)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x1013u);
    gPW->trace.push_back(idx);
    return (gPW->garbage & 0xffff0000u) | gPW->selfFacing;
}
float __fastcall PwSelfGetDistanceScale(void *, void *, void *other, float wallH)
{
    difftest::NotCounted nc;
    const auto *obj = static_cast<const PeopleWorld::FakeObj *>(other);
    gPW->trace.push_back(0x1128u);
    gPW->trace.push_back(obj->index);
    gPW->trace.push_back(std::bit_cast<uint32_t>(wallH));
    return gPW->otherDist[obj->index];
}
void __fastcall PwOnCloseChanged(void *, void *, uint32_t id, uint32_t added, uint32_t reason)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x1363u);
    gPW->trace.push_back(id);
    gPW->trace.push_back(added);
    // Low byte only: 0x523038 sets byte [ebp-0x30] and pushes a dword with uninitialised upper bytes; 0x51d6f0 reads uint8_t.
    gPW->trace.push_back(reason & 0xffu);
}
void __fastcall PwOnVisibleChanged(void *, void *, uint32_t id, uint32_t added, uint32_t reason)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x1364u);
    gPW->trace.push_back(id);
    gPW->trace.push_back(added);
    // Low byte only: 0x5242a2 sets byte [ebp-0x3c] and pushes a dword with uninitialised upper bytes; 0x51e670 reads uint8_t.
    gPW->trace.push_back(reason & 0xffu);
}
void *__fastcall PwSelfItsGetSimObject(void *, void *)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x2008u);
    return gPW->Person();
}
void *__fastcall PwModuleGetPersons(void *, void *)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x3045u);
    return &gPW->personList;
}
void *__fastcall PwOtherFaceGetSimObject(void *self, void *)
{
    difftest::NotCounted nc;
    const auto *obj = static_cast<const PeopleWorld::FakeObj *>(self);
    gPW->trace.push_back(0x4008u);
    gPW->trace.push_back(obj->index);
    return &gPW->otherSims[obj->index];
}
uint32_t __fastcall PwOtherGetObjectId(void *self, void *)
{
    difftest::NotCounted nc;
    const auto *obj = static_cast<const PeopleWorld::FakeObj *>(self);
    gPW->trace.push_back(0x5047u);
    gPW->trace.push_back(obj->index);
    return (gPW->garbage & 0xffff0000u) | static_cast<uint16_t>(gPW->otherId[obj->index]);
}
uint32_t __fastcall PwOtherIsAvailable(void *self, void *)
{
    difftest::NotCounted nc;
    const auto *obj = static_cast<const PeopleWorld::FakeObj *>(self);
    gPW->trace.push_back(0x5188u);
    gPW->trace.push_back(obj->index);
    return (gPW->garbage & 0xffffff00u) | gPW->otherAvailable[obj->index];
}
uint32_t __fastcall PwOtherGetCategory(void *self, void *)
{
    difftest::NotCounted nc;
    const auto *obj = static_cast<const PeopleWorld::FakeObj *>(self);
    gPW->trace.push_back(0x5036u);
    gPW->trace.push_back(obj->index);
    return (gPW->garbage & 0xffff0000u) | static_cast<uint16_t>(gPW->otherLevel[obj->index]);
}
void *__fastcall PwOtherGetFixedPos(void *self, void *)
{
    difftest::NotCounted nc;
    const auto *obj = static_cast<const PeopleWorld::FakeObj *>(self);
    gPW->trace.push_back(0x5033u);
    gPW->trace.push_back(obj->index);
    return gPW->otherPos[obj->index];
}
float __fastcall PwWorldDbGetWallHeight(void *, void *)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x6095u);
    return gPW->wallHeight;
}
uint32_t __fastcall PwWorldDbRelease(void *, void *)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x6002u);
    return --gPW->worldDbRefs;
}
uint32_t __fastcall PwFrameworkGetSystemService(void *, void *, uint32_t sid, uint32_t iid, void **out)
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x7005u);
    gPW->trace.push_back(sid);
    gPW->trace.push_back(iid);
    ++gPW->worldDbRefs;
    *out = &gPW->worldDbObj;
    return 1;
}

void WirePeopleWorld(PeopleWorld &pw)
{
    pw.primaryVt[13] = reinterpret_cast<void *>(&PwSelfGetAttribute);
    pw.primaryVt[33] = reinterpret_cast<void *>(&PwSelfGetFixedPos);
    pw.primaryVt[36] = reinterpret_cast<void *>(&PwSelfGetCategory);
    pw.primaryVt[63] = reinterpret_cast<void *>(&PwSelfGetObjectModule);
    pw.primaryVt[128] = reinterpret_cast<void *>(&PwSelfGetDistanceScale);
    pw.primaryVt[188] = reinterpret_cast<void *>(&PwSelfIsAvailable);
    pw.primaryVt[363] = reinterpret_cast<void *>(&PwOnCloseChanged);
    pw.primaryVt[364] = reinterpret_cast<void *>(&PwOnVisibleChanged);
    pw.itsVt[8] = reinterpret_cast<void *>(&PwSelfItsGetSimObject);
    pw.moduleVt[45] = reinterpret_cast<void *>(&PwModuleGetPersons);
    pw.otherFaceVt[8] = reinterpret_cast<void *>(&PwOtherFaceGetSimObject);
    pw.otherSimVt[33] = reinterpret_cast<void *>(&PwOtherGetFixedPos);
    pw.otherSimVt[36] = reinterpret_cast<void *>(&PwOtherGetCategory);
    pw.otherSimVt[47] = reinterpret_cast<void *>(&PwOtherGetObjectId);
    pw.otherSimVt[188] = reinterpret_cast<void *>(&PwOtherIsAvailable);
    pw.worldDbVt[2] = reinterpret_cast<void *>(&PwWorldDbRelease);
    pw.worldDbVt[95] = reinterpret_cast<void *>(&PwWorldDbGetWallHeight);
    pw.frameworkVt[5] = reinterpret_cast<void *>(&PwFrameworkGetSystemService);

    void *const primaryVtPtr = pw.primaryVt;
    std::memcpy(pw.personBuf, &primaryVtPtr, sizeof(primaryVtPtr));
    void *const itsVtPtr = pw.itsVt;
    std::memcpy(pw.personBuf + offsetof(cTSPerson, mITS), &itsVtPtr, sizeof(itsVtPtr));
}

void BuildPeopleList(PeopleWorld &pw)
{
    uint32_t out = 0;
    for (uint32_t i = 0; i < pw.otherCount; ++i) {
        if (pw.includeSelf && i == pw.selfSlotInList)
            pw.personPtrs[out++] = reinterpret_cast<ifaces::cITSPerson *>(pw.personBuf + offsetof(cTSPerson, mITS));
        pw.personPtrs[out++] = reinterpret_cast<ifaces::cITSPerson *>(&pw.otherFaces[i]);
    }
    if (pw.includeSelf && pw.selfSlotInList >= pw.otherCount)
        pw.personPtrs[out++] = reinterpret_cast<ifaces::cITSPerson *>(pw.personBuf + offsetof(cTSPerson, mITS));
    pw.personList.mBegin = pw.personPtrs;
    pw.personList.mEnd = pw.personPtrs + out;
    pw.personList.mEndCapacity = pw.personPtrs + out;
}

cIGZFrameWork *__cdecl StandGetFramework()
{
    difftest::NotCounted nc;
    gPW->trace.push_back(0x14323fu);
    return reinterpret_cast<cIGZFrameWork *>(&gPW->frameworkObj);
}

DIFF_TEST(TSPerson6_UpdateClosePeople, 0x522e40)
{
    svcfx::AllocatorScope allocator;
    shape::StandIn fwStand(0x14323f, &RZFramework, &StandGetFramework);

    auto *const worldDbCell = ctx.image.At<void *>(worldsvc::kWorldDbCell);
    void *const savedWorldDb = *worldDbCell;

    const auto orig = ctx.Original<void(__thiscall *)(void *)>(0x522e40);
    shape::DeleteRecorder crtDeletes;

    // Warm allocator.
    {
        PersonIdSet warm;
        warm.insert(1);
    }

    static constexpr int16_t kIds[] = {-5, -1, 1, 2, 7, 42, 0x7fff};
    static constexpr float kDists[] = {0.0f, 1.5f, 2.49f, 2.5f, 2.75f, 3.0f, 3.01f, 5.0f};

    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed ^ 0x522e40u);
        PeopleWorld pwA, pwB;
        WirePeopleWorld(pwA);
        WirePeopleWorld(pwB);

        const uint32_t selfAvail = Chance(rng, 8) ? 0u : 1u;
        const int16_t selfLvl = static_cast<int16_t>(Pick(rng, 3));
        const float wallH = 2.0f + static_cast<float>(Pick(rng, 4));
        const uint8_t notifyFlag = Chance(rng, 3) ? 0u : 1u;
        const bool cachedDb = !Chance(rng, 4);
        const uint32_t count = Pick(rng, PeopleWorld::kMaxOthers + 1);
        const bool incSelf = Chance(rng, 2);
        const uint32_t selfPosIdx = Pick(rng, count + 1);
        const uint32_t garb = rng();

        std::vector<int16_t> initialIds;
        for (uint32_t i = 0; i < count; ++i) {
            const int16_t id = PickOf(rng, kIds);
            const uint32_t avail = Chance(rng, 4) ? 0u : 1u;
            const int16_t lvl = Chance(rng, 3) ? static_cast<int16_t>(selfLvl + 1) : selfLvl;
            const float dist = PickOf(rng, kDists);
            pwA.otherId[i] = pwB.otherId[i] = id;
            pwA.otherAvailable[i] = pwB.otherAvailable[i] = avail;
            pwA.otherLevel[i] = pwB.otherLevel[i] = lvl;
            pwA.otherDist[i] = pwB.otherDist[i] = dist;
            if (Chance(rng, 2)) initialIds.push_back(id);
        }
        if (Chance(rng, 3)) initialIds.push_back(99);

        auto setup = [&](PeopleWorld &pw) {
            pw.selfAvailable = selfAvail;
            pw.selfLevel = selfLvl;
            pw.wallHeight = wallH;
            pw.otherCount = count;
            pw.includeSelf = incSelf;
            pw.selfSlotInList = selfPosIdx;
            pw.garbage = garb;
            pw.Person()->mITS.mUnidentified33C = notifyFlag;
            pw.trace.reserve(1024);
            BuildPeopleList(pw);
        };
        setup(pwA);
        setup(pwB);

        std::vector<int16_t> finalA, finalB;
        auto runSide = [&](PeopleWorld &pw, std::vector<int16_t> &outIds, auto fn) {
            difftest::AllocationCounter allocs;
            {
                auto *const setPtr = &pw.Person()->mITS.mClosePeople;
                ::new (setPtr) PersonIdSet();
                for (int16_t id : initialIds) setPtr->insert(id);
                *worldDbCell = cachedDb ? &pw.worldDbObj : nullptr;
                gPW = &pw;
                crtDeletes.Begin();
                fn(pw.Person());
                crtDeletes.End();
                gPW = nullptr;
                if (crtDeletes.Count() != 0)
                    ctx.Fail("UpdateClosePeople seed %u: unexpected %d CRT deletes (must use GZServiceAllocator)", seed,
                             crtDeletes.Count());
                crtDeletes.Release();
                {
                    difftest::NotCounted nc;
                    outIds.assign(setPtr->begin(), setPtr->end());
                }
                setPtr->~PersonIdSet();
            }
            if (allocs.Blocks() != 0)
                ctx.Fail("UpdateClosePeople seed %u: leaked %lld blocks", seed, static_cast<long long>(allocs.Blocks()));
        };

        runSide(pwA, finalA, [&](OurPerson *p) { orig(p); });
        const bool cachedAfterA = (*worldDbCell == &pwA.worldDbObj);
        runSide(pwB, finalB, [&](OurPerson *p) { p->UpdateClosePeople(); });
        const bool cachedAfterB = (*worldDbCell == &pwB.worldDbObj);

        ++ctx.cases;
        if (finalA != finalB) ctx.Fail("UpdateClosePeople seed %u: final mClosePeople mismatch", seed);
        if (pwA.trace != pwB.trace) ctx.Fail("UpdateClosePeople seed %u: trace mismatch", seed);
        if (pwA.worldDbRefs != pwB.worldDbRefs || cachedAfterA != cachedAfterB)
            ctx.Fail("UpdateClosePeople seed %u: worldDb refcount/cache mismatch", seed);
    }

    // Verify GetNextClosePerson (0x519d90, cTSPersonSlice5.cpp) walks negative int16_t ids in PersonIdSet identically.
    {
        struct FakeCtx { void **vt; };
        struct FakeTbl { void **vt; };
        struct FakeOther { void **vt; };
        static FakeOther otherObj;
        static FakeTbl tblObj;
        struct Helper {
            static void *__fastcall GetTable(void *, void *) { return &tblObj; }
            static void *__fastcall FindObj(void *, void *, int32_t) { return &otherObj; }
            static uint32_t __fastcall TestFlags(void *, void *, uint32_t) { return 0; }
        };
        void *ctxVt[32] = {};
        void *tblVt[32] = {};
        void *otherVt[32] = {};
        otherObj.vt = otherVt;
        tblObj.vt = tblVt;
        FakeCtx ctxObj{ctxVt};
        ctxVt[26] = reinterpret_cast<void *>(&Helper::GetTable);
        tblVt[29] = reinterpret_cast<void *>(&Helper::FindObj);
        otherVt[25] = reinterpret_cast<void *>(&Helper::TestFlags);

        PeopleWorld pwA, pwB;
        WirePeopleWorld(pwA);
        WirePeopleWorld(pwB);
        void *const ctxPtr = &ctxObj;
        std::memcpy(&pwA.Person()->mContext, &ctxPtr, sizeof(ctxPtr));
        std::memcpy(&pwB.Person()->mContext, &ctxPtr, sizeof(ctxPtr));
        ::new (&pwA.Person()->mITS.mClosePeople) PersonIdSet();
        ::new (&pwB.Person()->mITS.mClosePeople) PersonIdSet();
        pwA.Person()->mITS.mClosePeople.insert(-5);
        pwA.Person()->mITS.mClosePeople.insert(7);
        pwB.Person()->mITS.mClosePeople.insert(-5);
        pwB.Person()->mITS.mClosePeople.insert(7);

        const auto origNext = ctx.Original<uint8_t(__thiscall *)(void *, uint16_t *, float *, float *)>(0x519d90);
        uint16_t idA = static_cast<uint16_t>(int16_t{-5});
        uint16_t idB = static_cast<uint16_t>(int16_t{-5});
        const uint8_t retA = origNext(&pwA.Person()->mITS, &idA, nullptr, nullptr);
        const uint8_t retB = Ours(pwB.Person()->mITS).GetNextClosePerson(&idB, nullptr, nullptr);
        ++ctx.cases;
        if (retA != retB || idA != idB || retB != 1 || idB != 7)
            ctx.Fail("UpdateClosePeople signed GetNextClosePerson check failed: ret %u/%u id %u/%u", retA, retB, idA, idB);

        pwA.Person()->mITS.mClosePeople.~PersonIdSet();
        pwB.Person()->mITS.mClosePeople.~PersonIdSet();
    }

    *worldDbCell = savedWorldDb;
}

DIFF_TEST(TSPerson6_UpdateVisiblePeople, 0x523fe0)
{
    svcfx::AllocatorScope allocator;
    const auto orig = ctx.Original<void(__thiscall *)(void *)>(0x523fe0);
    shape::DeleteRecorder crtDeletes;

    {
        PersonIdSet warm;
        warm.insert(1);
    }

    static constexpr int16_t kIds[] = {-7, -1, 1, 2, 5, 19, 0x7fff};
    // Offsets in tiles (16.16 fixed point): covers inside cone, boundary, outside cone, near/mid/far distances.
    static constexpr int32_t kTileOffsets[] = {0, 1 << 15, 1 << 16, 2 << 16, (5 << 15), 3 << 16, (7 << 15),
                                               -(1 << 16), -(2 << 16), -(3 << 16)};

    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed ^ 0x523fe0u);
        PeopleWorld pwA, pwB;
        WirePeopleWorld(pwA);
        WirePeopleWorld(pwB);

        const uint32_t selfAvail = Chance(rng, 8) ? 0u : 1u;
        const int16_t selfLvl = static_cast<int16_t>(Pick(rng, 3));
        const int32_t baseX = static_cast<int32_t>(Pick(rng, 20)) << 16;
        const int32_t baseY = static_cast<int32_t>(Pick(rng, 20)) << 16;
        const uint16_t facing = static_cast<uint16_t>(Pick(rng, 8));
        const uint8_t notifyFlag = Chance(rng, 3) ? 0u : 1u;
        const uint32_t count = Pick(rng, PeopleWorld::kMaxOthers + 1);
        const bool incSelf = Chance(rng, 2);
        const uint32_t selfPosIdx = Pick(rng, count + 1);
        const uint32_t garb = rng();

        std::vector<int16_t> initialIds;
        for (uint32_t i = 0; i < count; ++i) {
            const int16_t id = PickOf(rng, kIds);
            const uint32_t avail = Chance(rng, 4) ? 0u : 1u;
            const int16_t lvl = Chance(rng, 3) ? static_cast<int16_t>(selfLvl + 1) : selfLvl;
            const int32_t ox = baseX + PickOf(rng, kTileOffsets);
            const int32_t oy = baseY + PickOf(rng, kTileOffsets);
            pwA.otherId[i] = pwB.otherId[i] = id;
            pwA.otherAvailable[i] = pwB.otherAvailable[i] = avail;
            pwA.otherLevel[i] = pwB.otherLevel[i] = lvl;
            pwA.otherPos[i][0] = pwB.otherPos[i][0] = ox;
            pwA.otherPos[i][1] = pwB.otherPos[i][1] = oy;
            if (Chance(rng, 2)) initialIds.push_back(id);
        }
        if (Chance(rng, 3)) initialIds.push_back(77);

        auto setup = [&](PeopleWorld &pw) {
            pw.selfAvailable = selfAvail;
            pw.selfLevel = selfLvl;
            pw.selfPos[0] = baseX;
            pw.selfPos[1] = baseY;
            pw.selfFacing = facing;
            pw.otherCount = count;
            pw.includeSelf = incSelf;
            pw.selfSlotInList = selfPosIdx;
            pw.garbage = garb;
            pw.Person()->mITS.mUnidentified33D = notifyFlag;
            pw.trace.reserve(1024);
            BuildPeopleList(pw);
        };
        setup(pwA);
        setup(pwB);

        std::vector<int16_t> finalA, finalB;
        auto runSide = [&](PeopleWorld &pw, std::vector<int16_t> &outIds, auto fn) {
            difftest::AllocationCounter allocs;
            {
                auto *const setPtr = &pw.Person()->mITS.mVisiblePeople;
                ::new (setPtr) PersonIdSet();
                for (int16_t id : initialIds) setPtr->insert(id);
                gPW = &pw;
                crtDeletes.Begin();
                fn(pw.Person());
                crtDeletes.End();
                gPW = nullptr;
                if (crtDeletes.Count() != 0)
                    ctx.Fail("UpdateVisiblePeople seed %u: unexpected %d CRT deletes (must use GZServiceAllocator)", seed,
                             crtDeletes.Count());
                crtDeletes.Release();
                {
                    difftest::NotCounted nc;
                    outIds.assign(setPtr->begin(), setPtr->end());
                }
                setPtr->~PersonIdSet();
            }
            if (allocs.Blocks() != 0)
                ctx.Fail("UpdateVisiblePeople seed %u: leaked %lld blocks", seed, static_cast<long long>(allocs.Blocks()));
        };

        runSide(pwA, finalA, [&](OurPerson *p) { orig(p); });
        runSide(pwB, finalB, [&](OurPerson *p) { p->UpdateVisiblePeople(); });

        ++ctx.cases;
        if (finalA != finalB) ctx.Fail("UpdateVisiblePeople seed %u: final mVisiblePeople mismatch", seed);
        if (pwA.trace != pwB.trace) ctx.Fail("UpdateVisiblePeople seed %u: trace mismatch", seed);
    }
}

// ---- 8: cTSLearnedBehaviors::TickTargetCooldown (0x55d360) ----

struct CooldownTestState {
    std::vector<uint32_t> trace;
    bool qiOk = false;
    bool qiWritePtrOnFail = false;
    uint16_t owner2Word = 0;
    bool hasTable7 = false;
    bool getKey1Ok = false;
    int32_t key1Val = 0;
    bool getKey2Ok = false;
    int32_t key2Val = 0;
    uint32_t garbage = 0;
    int32_t objRefs = 1;
};

CooldownTestState *gCD = nullptr;

struct FakeCdObj {
    void **vt;
};
void *gCdTargetVt[4] = {};
void *gCdObjVt[320] = {};
void *gCdTablesVt[40] = {};
FakeCdObj gCdTarget{gCdTargetVt};
FakeCdObj gCdObj{gCdObjVt};
FakeCdObj gCdTables{gCdTablesVt};

uint32_t __fastcall CdTargetQI(void *, void *, uint32_t iid, void **out)
{
    difftest::NotCounted nc;
    gCD->trace.push_back(0x1000u);
    gCD->trace.push_back(iid);
    if (gCD->qiOk) {
        ++gCD->objRefs;
        *out = &gCdObj;
        return (gCD->garbage & 0xffffff00u) | 1u;
    }
    if (gCD->qiWritePtrOnFail) {
        ++gCD->objRefs;
        *out = &gCdObj;
    }
    return gCD->garbage & 0xffffff00u;
}
uint32_t __fastcall CdTargetAddRef(void *, void *) { return 2; }
uint32_t __fastcall CdTargetRelease(void *, void *) { return 1; }
uint32_t __fastcall CdObjRelease(void *, void *)
{
    difftest::NotCounted nc;
    gCD->trace.push_back(0x2002u);
    return static_cast<uint32_t>(--gCD->objRefs);
}
uint32_t __fastcall CdObjGetOwner2Word(void *, void *, uint32_t idx)
{
    difftest::NotCounted nc;
    gCD->trace.push_back(0x2017u);
    gCD->trace.push_back(idx);
    return (gCD->garbage & 0xffff0000u) | gCD->owner2Word;
}
void *__fastcall CdObjGetDataTables(void *, void *)
{
    difftest::NotCounted nc;
    gCD->trace.push_back(0x2307u);
    return &gCdTables;
}
uint32_t __fastcall CdTablesHasTable(void *, void *, int32_t tableId)
{
    difftest::NotCounted nc;
    gCD->trace.push_back(0x3021u);
    gCD->trace.push_back(static_cast<uint32_t>(tableId));
    return (gCD->garbage & 0xffffff00u) | (gCD->hasTable7 ? 1u : 0u);
}
uint32_t __fastcall CdTablesGetValue(void *, void *, int32_t tableId, const DataTableValue *key, DataTableValue *out)
{
    difftest::NotCounted nc;
    gCD->trace.push_back(0x3026u);
    gCD->trace.push_back(static_cast<uint32_t>(tableId));
    gCD->trace.push_back(static_cast<uint32_t>(key->GetKind()));
    gCD->trace.push_back(static_cast<uint32_t>(key->AsInt()));
    if (key->AsInt() == 1) {
        if (!gCD->getKey1Ok) return gCD->garbage & 0xffffff00u;
        out->SetInt(gCD->key1Val);
        return (gCD->garbage & 0xffffff00u) | 1u;
    }
    if (key->AsInt() == 2) {
        if (!gCD->getKey2Ok) return gCD->garbage & 0xffffff00u;
        out->SetInt(gCD->key2Val);
        return (gCD->garbage & 0xffffff00u) | 1u;
    }
    return gCD->garbage & 0xffffff00u;
}
uint32_t __fastcall CdTablesSetValue(void *, void *, int32_t tableId, const DataTableValue *key, const DataTableValue *val)
{
    difftest::NotCounted nc;
    gCD->trace.push_back(0x3027u);
    gCD->trace.push_back(static_cast<uint32_t>(tableId));
    gCD->trace.push_back(static_cast<uint32_t>(key->GetKind()));
    gCD->trace.push_back(static_cast<uint32_t>(key->AsInt()));
    gCD->trace.push_back(static_cast<uint32_t>(val->GetKind()));
    gCD->trace.push_back(static_cast<uint32_t>(val->AsInt()));
    return 1;
}

DIFF_TEST(TSPerson6_TickTargetCooldown, 0x55d360)
{
    gCdTargetVt[0] = reinterpret_cast<void *>(&CdTargetQI);
    gCdTargetVt[1] = reinterpret_cast<void *>(&CdTargetAddRef);
    gCdTargetVt[2] = reinterpret_cast<void *>(&CdTargetRelease);
    gCdObjVt[2] = reinterpret_cast<void *>(&CdObjRelease);
    gCdObjVt[17] = reinterpret_cast<void *>(&CdObjGetOwner2Word);
    gCdObjVt[307] = reinterpret_cast<void *>(&CdObjGetDataTables);
    gCdTablesVt[21] = reinterpret_cast<void *>(&CdTablesHasTable);
    gCdTablesVt[26] = reinterpret_cast<void *>(&CdTablesGetValue);
    gCdTablesVt[27] = reinterpret_cast<void *>(&CdTablesSetValue);

    const auto orig = ctx.Original<void(__thiscall *)(void *)>(0x55d360);
    static constexpr int32_t kKey1Vals[] = {0, 1, -1, 42};
    static constexpr int32_t kKey2Vals[] = {-10, -1, 0, 1, 2, 10, 0x7fffffff};
    static constexpr uint16_t kOwner2Words[] = {0, 0x1ff, 0x200, 0x201, 0xffff, 0xfdff};

    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed ^ 0x55d360u);
        const bool hasTarget = !Chance(rng, 8);
        CooldownTestState stA, stB;
        stA.qiOk = stB.qiOk = !Chance(rng, 5);
        stA.qiWritePtrOnFail = stB.qiWritePtrOnFail = Chance(rng, 2);
        stA.owner2Word = stB.owner2Word = PickOf(rng, kOwner2Words);
        stA.hasTable7 = stB.hasTable7 = !Chance(rng, 5);
        stA.getKey1Ok = stB.getKey1Ok = !Chance(rng, 5);
        stA.key1Val = stB.key1Val = PickOf(rng, kKey1Vals);
        stA.getKey2Ok = stB.getKey2Ok = !Chance(rng, 5);
        stA.key2Val = stB.key2Val = PickOf(rng, kKey2Vals);
        stA.garbage = stB.garbage = rng();
        stA.trace.reserve(64);
        stB.trace.reserve(64);

        cTSLearnedBehaviors lbA, lbB;
        if (hasTarget) {
            lbA.SetTarget(reinterpret_cast<cIGZUnknown *>(&gCdTarget));
            lbB.SetTarget(reinterpret_cast<cIGZUnknown *>(&gCdTarget));
        }

        difftest::AllocationCounter allocs;
        gCD = &stA;
        orig(&lbA);
        gCD = &stB;
        if (seed & 1)
            cTSLearnedBehaviorsAdapters::TickTargetCooldown(&lbB, nullptr);
        else
            lbB.TickTargetCooldown();
        gCD = nullptr;

        ++ctx.cases;
        if (allocs.Blocks() != 0)
            ctx.Fail("TickTargetCooldown seed %u: leaked %lld blocks", seed, static_cast<long long>(allocs.Blocks()));
        if (stA.trace != stB.trace || stA.objRefs != stB.objRefs || stA.objRefs != 1)
            ctx.Fail("TickTargetCooldown seed %u: trace (%zu/%zu) or refs (%d/%d) mismatch", seed, stA.trace.size(),
                     stB.trace.size(), stA.objRefs, stB.objRefs);
    }
}

// ---- 9: cEdithObjectModule::GetPersons (slot 45, 0x4283e0) ----

DIFF_TEST(TSPerson6_EdithObjectModuleGetPersons, 0x4283e0)
{
    const auto orig = ctx.Original<void *(__thiscall *)(void *)>(0x4283e0);
    std::vector<uint8_t> storage(sizeof(cEdithObjectModule) + 64, 0xaa);
    for (uint32_t offset = 0; offset < 64; offset += 4) {
        auto *const mod = reinterpret_cast<cEdithObjectModule *>(storage.data() + offset);
        void *const a = orig(mod);
        void *const b = mod->cEdithObjectModule::GetPersons();
        ++ctx.cases;
        if (a != b || b != &mod->mPersons)
            ctx.Fail("EdithObjectModule::GetPersons offset %u: orig=%p ours=%p expected=%p", offset, a, b, &mod->mPersons);
    }
}

} // namespace
