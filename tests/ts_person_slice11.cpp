// Differential tests for cTSPerson slice 11a + WantMemoryStore::CollectMemoriesForGuid (lane 261221t):
//   - 0x550ff0 WantMemoryStore::CollectMemoriesForGuid (src/ts/cTSWantSimulator.cpp)
//   - 0x51c530 cTSPersonITS::IsPrimaryOwnerOf (cITSPerson slot 144, src/ts/cTSPersonSlice11.cpp)
//   - 0x517b90 cTSPersonITS::GetInteractionFactor (cITSPerson slot 78, src/ts/cTSPersonSlice11.cpp)
//   - 0x517030 cTSPerson::CollectReachableRooms (primary slot 367, src/ts/cTSPersonSlice11.cpp)
//
// Narrowing (docs/verification.md):
//   - 0x550ff0: all stored memory pointers and `out` are non-null (unchecked in original); `out->size` stays below
//     kMaxMemoryListSize (0x15555555).
//   - 0x51c530: non-null GetAttributeTable() on single-tile objects and non-null GetObjectInfo() / GetLinkedInfo() /
//     GetDefinition() / GetMainObject() on multi-tile objects (unchecked in original).
//   - 0x517b90: finite coordinates, weights, radii, and positive finite exponents in steady-state float mode;
//     non-null table entry when GetTableEntry() returned non-null on the first check (unchecked in original).
//   - 0x517030: non-null GetObjectModule() / GetObjectGroupSet(0xf) / portal pointers / AdjacentRooms() /
//     GetFunctionTable() / GetHost() when reached (unchecked in original); `treeId` upper 16 bits in RunTree are
//     masked to 16 bits (original stores `mov word ptr [ebp+0xc], ax` and pushes uninitialised upper stack word).
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSWantInstance.h"
#include "ifaces/cTSObject.h"
#include "rz/GameAllocator.h"
#include "rz/ServiceGetters.h"
#include "simantics/cTSInteraction.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <set>
#include <unordered_set>
#include <utility>
#include <vector>

TS2_OWNED_STATIC(uint32_t, 1014408);

namespace {

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }
template <typename T, size_t N> T PickOf(std::mt19937 &rng, const T (&values)[N])
{
    return values[Pick(rng, static_cast<uint32_t>(N))];
}

uint32_t Dirty16(std::mt19937 &rng, int16_t v)
{
    return (rng() & 0xffff0000u) | static_cast<uint16_t>(v);
}

uint32_t Dirty8(std::mt19937 &rng, uint8_t v)
{
    return (rng() & 0xffffff00u) | v;
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDeleteSized(void *p, size_t size) { ::operator delete(p, size); }

template <typename T> struct ScopedGlobal {
    T &slot;
    T saved;
    explicit ScopedGlobal(T &target) : slot(target), saved(target) {}
    ~ScopedGlobal() { slot = saved; }
    ScopedGlobal(const ScopedGlobal &) = delete;
    ScopedGlobal &operator=(const ScopedGlobal &) = delete;
};

struct Trace {
    std::vector<uint32_t> words;
    void Push(uint32_t w)
    {
        difftest::NotCounted nc;
        words.push_back(w);
    }
};

Trace *gTrace = nullptr;

// ============================================================================
// 1. WantMemoryStore::CollectMemoriesForGuid (0x550ff0)
// ============================================================================

struct FakeWantMemory {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t hiddenReturn; // dirty upper bits allowed; only al tested
};

uint32_t __fastcall WantMem_AddRef(FakeWantMemory *self, void *)
{
    ++self->refs;
    if (gTrace) {
        gTrace->Push(0x101u);
        gTrace->Push(self->id);
        gTrace->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

uint32_t __fastcall WantMem_Release(FakeWantMemory *self, void *)
{
    --self->refs;
    if (gTrace) {
        gTrace->Push(0x102u);
        gTrace->Push(self->id);
        gTrace->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

uint32_t __fastcall WantMem_IsFlag10Set(FakeWantMemory *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x11cu);
        gTrace->Push(self->id);
        gTrace->Push(self->hiddenReturn & 0xffu);
    }
    return self->hiddenReturn;
}

void *gWantMemVt[32]{};
const bool gWantMemVtInit = [] {
    gWantMemVt[1] = reinterpret_cast<void *>(&WantMem_AddRef);
    gWantMemVt[2] = reinterpret_cast<void *>(&WantMem_Release);
    gWantMemVt[28] = reinterpret_cast<void *>(&WantMem_IsFlag10Set);
    return true;
}();

std::vector<uint32_t> DumpMemoryList(const MemoryList &list)
{
    std::vector<uint32_t> out;
    out.push_back(list.size);
    for (MemoryNode *node = list.head->next; node != list.head; node = node->next) {
        const auto *mem = reinterpret_cast<const FakeWantMemory *>(node->memory);
        out.push_back(mem ? mem->id : 0xffffffffu);
    }
    return out;
}

DIFF_TEST(TSPerson11_WantMemoryStore_CollectMemoriesForGuid, 0x550ff0)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch patchNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624, shape::CodeOf(&GameDeleteSized)};
    const auto orig = ctx.Original<void(__thiscall *)(WantMemoryStore *, uint32_t, MemoryList *)>(0x550ff0);

    static constexpr uint32_t kGuids[] = {0u, 1u, 0xad9acd9au, 0x12345678u, 0xdeadbeefu, 0xffffffffu};

    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed ^ 0x550ff0u);

        FakeWantMemory poolA[12]{};
        FakeWantMemory poolB[12]{};
        for (uint32_t i = 0; i < 12; ++i) {
            const uint8_t hidden = Chance(rng, 2) ? static_cast<uint8_t>(1 + Pick(rng, 255)) : 0u;
            const uint32_t hiddenWord = Dirty8(rng, hidden);
            const int32_t baseRefs = static_cast<int32_t>(1 + Pick(rng, 4));
            poolA[i] = {gWantMemVt, i + 1, baseRefs, hiddenWord};
            poolB[i] = {gWantMemVt, i + 1, baseRefs, hiddenWord};
        }

        alignas(8) uint8_t storeRawA[sizeof(WantMemoryStore)]{};
        alignas(8) uint8_t storeRawB[sizeof(WantMemoryStore)]{};
        auto *const storeA = reinterpret_cast<WantMemoryStore *>(storeRawA);
        auto *const storeB = reinterpret_cast<WantMemoryStore *>(storeRawB);
        storeA->Construct();
        storeB->Construct();

        const uint32_t numGuids = Pick(rng, 5);
        for (uint32_t g = 0; g < numGuids; ++g) {
            const uint32_t guid = PickOf(rng, kGuids);
            MemoryList &listA = storeA->byGuid[guid];
            MemoryList &listB = storeB->byGuid[guid];
            const uint32_t count = Pick(rng, 6);
            for (uint32_t k = 0; k < count; ++k) {
                const uint32_t idx = Pick(rng, 12);
                listA.Append(reinterpret_cast<ifaces::cITSWantInstance *>(&poolA[idx]));
                listB.Append(reinterpret_cast<ifaces::cITSWantInstance *>(&poolB[idx]));
            }
        }

        MemoryList outA;
        MemoryList outB;
        const uint32_t preOut = Pick(rng, 3);
        for (uint32_t k = 0; k < preOut; ++k) {
            const uint32_t idx = Pick(rng, 12);
            outA.Append(reinterpret_cast<ifaces::cITSWantInstance *>(&poolA[idx]));
            outB.Append(reinterpret_cast<ifaces::cITSWantInstance *>(&poolB[idx]));
        }

        const uint32_t queryGuid = Chance(rng, 4) ? rng() : PickOf(rng, kGuids);

        Trace tA, tB;
        long long blocksA = 0, bytesA = 0, blocksB = 0, bytesB = 0;
        gTrace = &tA;
        {
            difftest::AllocationCounter ac;
            orig(storeA, queryGuid, &outA);
            blocksA = ac.Blocks();
            bytesA = ac.Bytes();
        }
        gTrace = &tB;
        {
            difftest::AllocationCounter ac;
            storeB->CollectMemoriesForGuid(queryGuid, &outB);
            blocksB = ac.Blocks();
            bytesB = ac.Bytes();
        }
        gTrace = nullptr;

        ++ctx.cases;
        if (blocksA != blocksB || bytesA != bytesB) {
            ctx.Fail("CollectMemoriesForGuid seed %u: alloc mismatch (%lld/%lld vs %lld/%lld)", seed, blocksA, bytesA,
                     blocksB, bytesB);
        }
        if (tA.words != tB.words) {
            ctx.Fail("CollectMemoriesForGuid seed %u: trace mismatch (%zu vs %zu)", seed, tA.words.size(), tB.words.size());
        }
        if (DumpMemoryList(outA) != DumpMemoryList(outB)) {
            ctx.Fail("CollectMemoriesForGuid seed %u: output list mismatch (%u vs %u)", seed, outA.size, outB.size);
        }
        if (storeA->byGuid.size() != storeB->byGuid.size()) {
            ctx.Fail("CollectMemoriesForGuid seed %u: store map size mismatch (%zu vs %zu)", seed, storeA->byGuid.size(),
                     storeB->byGuid.size());
        } else {
            auto itA = storeA->byGuid.begin();
            auto itB = storeB->byGuid.begin();
            for (; itA != storeA->byGuid.end(); ++itA, ++itB) {
                if (itA->first != itB->first || DumpMemoryList(itA->second) != DumpMemoryList(itB->second)) {
                    ctx.Fail("CollectMemoriesForGuid seed %u: store map content mismatch at guid %#x", seed, itA->first);
                    break;
                }
            }
        }
        for (uint32_t i = 0; i < 12; ++i) {
            if (poolA[i].refs != poolB[i].refs) {
                ctx.Fail("CollectMemoriesForGuid seed %u: refcount mismatch on item %u (%d vs %d)", seed, i,
                         poolA[i].refs, poolB[i].refs);
            }
        }

        // Destroy cleanly (MemoryList destructors release fakes, then WantMemoryStore destructors).
        storeA->Destruct();
        storeB->Destruct();
    }
}

// ============================================================================
// 2. cTSPersonITS::IsPrimaryOwnerOf (0x51c530, cITSPerson slot 144)
// ============================================================================

struct FakeRelTable {
    void **vt;
    uint32_t id;
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> rows; // row -> {valueCount, col1Value}
    std::vector<uint32_t> order;
};

uint32_t __fastcall Rel_GetValueCount(FakeRelTable *self, void *, uint32_t person)
{
    const auto it = self->rows.find(person);
    const uint32_t count = (it != self->rows.end()) ? it->second.first : 0u;
    if (gTrace) {
        gTrace->Push(0x205u);
        gTrace->Push(self->id);
        gTrace->Push(person);
        gTrace->Push(count);
    }
    return count;
}

uint32_t __fastcall Rel_GetValue(FakeRelTable *self, void *, uint32_t person, uint32_t col)
{
    const auto it = self->rows.find(person);
    const uint32_t val = (it != self->rows.end()) ? it->second.second : 0u;
    if (gTrace) {
        gTrace->Push(0x209u);
        gTrace->Push(self->id);
        gTrace->Push(person);
        gTrace->Push(col);
        gTrace->Push(val);
    }
    return val;
}

uint32_t __fastcall Rel_GetFirstPerson(FakeRelTable *self, void *)
{
    const uint32_t first = self->order.empty() ? 0xffffffffu : self->order.front();
    if (gTrace) {
        gTrace->Push(0x20cu);
        gTrace->Push(self->id);
        gTrace->Push(first);
    }
    return first;
}

uint32_t __fastcall Rel_GetNextPerson(FakeRelTable *self, void *, uint32_t person)
{
    uint32_t next = 0xffffffffu;
    for (size_t i = 0; i < self->order.size(); ++i) {
        if (self->order[i] == person) {
            if (i + 1 < self->order.size()) next = self->order[i + 1];
            break;
        }
    }
    if (gTrace) {
        gTrace->Push(0x20du);
        gTrace->Push(self->id);
        gTrace->Push(person);
        gTrace->Push(next);
    }
    return next;
}

void *gRelVt[16]{};
const bool gRelVtInit = [] {
    gRelVt[5] = reinterpret_cast<void *>(&Rel_GetValueCount);
    gRelVt[9] = reinterpret_cast<void *>(&Rel_GetValue);
    gRelVt[12] = reinterpret_cast<void *>(&Rel_GetFirstPerson);
    gRelVt[13] = reinterpret_cast<void *>(&Rel_GetNextPerson);
    return true;
}();

struct FakeAttrDef {
    void **vt;
    uint32_t id;
    std::vector<uint32_t> flagsSeq;
    size_t cursor;
};

uint32_t __fastcall AttrDef_GetFlags(FakeAttrDef *self, void *, uint32_t index)
{
    const uint32_t val = self->flagsSeq.empty()
                             ? 0u
                             : self->flagsSeq[self->cursor < self->flagsSeq.size() ? self->cursor++ : self->flagsSeq.size() - 1];
    if (gTrace) {
        gTrace->Push(0x213u);
        gTrace->Push(self->id);
        gTrace->Push(index);
        gTrace->Push(val);
    }
    return val;
}

void *gAttrDefVt[8]{};
const bool gAttrDefVtInit = [] {
    gAttrDefVt[3] = reinterpret_cast<void *>(&AttrDef_GetFlags);
    return true;
}();

struct FakeObjInfo {
    void **vt;
    uint32_t id;
    FakeObjInfo *linked;
    FakeAttrDef *def;
};

void *__fastcall Info_GetDef(FakeObjInfo *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x224u);
        gTrace->Push(self->id);
    }
    return self->def;
}

void *__fastcall Info_GetLinked(FakeObjInfo *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x22bu);
        gTrace->Push(self->id);
    }
    return self->linked;
}

void *gObjInfoVt[32]{};
const bool gObjInfoVtInit = [] {
    gObjInfoVt[4] = reinterpret_cast<void *>(&Info_GetDef);
    gObjInfoVt[27] = reinterpret_cast<void *>(&Info_GetLinked);
    return true;
}();

struct FakeOwnerObj;
struct FakeHost {
    void **vt;
    uint32_t id;
    FakeHost *next;
    FakeOwnerObj *mainObj;
};

void *__fastcall Host_GetNext(FakeHost *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x237u);
        gTrace->Push(self->id);
        gTrace->Push(self->next ? self->next->id : 0u);
    }
    return self->next;
}

void *__fastcall Host_GetMain(FakeHost *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x23bu);
        gTrace->Push(self->id);
    }
    return self->mainObj;
}

void *gHostVt[16]{};
const bool gHostVtInit = [] {
    gHostVt[7] = reinterpret_cast<void *>(&Host_GetNext);
    gHostVt[11] = reinterpret_cast<void *>(&Host_GetMain);
    return true;
}();

struct FakeTracker {
    void **vt;
    uint32_t id;
    int32_t refs;
    FakeHost *host;
};

uint32_t __fastcall Tracker_Release(FakeTracker *self, void *)
{
    --self->refs;
    if (gTrace) {
        gTrace->Push(0x242u);
        gTrace->Push(self->id);
        gTrace->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

void *__fastcall Tracker_GetHost(FakeTracker *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x246u);
        gTrace->Push(self->id);
        gTrace->Push(self->host ? self->host->id : 0u);
    }
    return self->host;
}

void *gTrackerVt[12]{};
const bool gTrackerVtInit = [] {
    gTrackerVt[2] = reinterpret_cast<void *>(&Tracker_Release);
    gTrackerVt[6] = reinterpret_cast<void *>(&Tracker_GetHost);
    return true;
}();

struct FakeOwnerObj {
    void **vt;
    uint32_t id;
    uint32_t forwardsReturn;
    uint32_t qiReturn;
    FakeTracker *tracker;
    FakeAttrDef *attrTable;
    FakeObjInfo *info;
    FakeRelTable *useCounters;
};

uint32_t __fastcall OwnerObj_QI(FakeOwnerObj *self, void *, uint32_t iid, void **out)
{
    if (gTrace) {
        gTrace->Push(0x250u);
        gTrace->Push(self->id);
        gTrace->Push(iid);
        gTrace->Push(self->qiReturn & 0xffu);
    }
    if ((self->qiReturn & 0xffu) != 0 && self->tracker) {
        ++self->tracker->refs;
        *out = self->tracker;
    } else if (self->tracker && (self->qiReturn & 0x100u) != 0) {
        // Test release even when QI returns false with a non-null out pointer.
        ++self->tracker->refs;
        *out = self->tracker;
    }
    return self->qiReturn;
}

void *__fastcall OwnerObj_GetInfo(FakeOwnerObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x251u);
        gTrace->Push(self->id);
    }
    return self->info;
}

void *__fastcall OwnerObj_GetAttr(FakeOwnerObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x254u);
        gTrace->Push(self->id);
    }
    return self->attrTable;
}

uint32_t __fastcall OwnerObj_Forwards(FakeOwnerObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x258u);
        gTrace->Push(self->id);
        gTrace->Push(self->forwardsReturn & 0xffu);
    }
    return self->forwardsReturn;
}

void *__fastcall OwnerObj_GetUseCounters(FakeOwnerObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x25du);
        gTrace->Push(self->id);
        gTrace->Push(self->useCounters ? self->useCounters->id : 0u);
    }
    return self->useCounters;
}

void *gOwnerObjVt[120]{};
const bool gOwnerObjVtInit = [] {
    gOwnerObjVt[0] = reinterpret_cast<void *>(&OwnerObj_QI);
    gOwnerObjVt[61] = reinterpret_cast<void *>(&OwnerObj_GetInfo);
    gOwnerObjVt[64] = reinterpret_cast<void *>(&OwnerObj_GetAttr);
    gOwnerObjVt[104] = reinterpret_cast<void *>(&OwnerObj_Forwards);
    gOwnerObjVt[109] = reinterpret_cast<void *>(&OwnerObj_GetUseCounters);
    return true;
}();

uint32_t gSimRowReturn = 0;
uint32_t __fastcall PersonFace_GetSimRow(void *, void *)
{
    if (gTrace) {
        gTrace->Push(0x260u);
        gTrace->Push(gSimRowReturn & 0xffffu);
    }
    return gSimRowReturn;
}

void *gPersonFaceVt[80]{};
const bool gPersonFaceVtInit = [] {
    gPersonFaceVt[57] = reinterpret_cast<void *>(&PersonFace_GetSimRow);
    return true;
}();

DIFF_TEST(TSPerson11_IsPrimaryOwnerOf, 0x51c530)
{
    shape::CodePatch patchNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624, shape::CodeOf(&GameDeleteSized)};
    const auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x51c530);

    static constexpr int16_t kSimRows[] = {0, 1, 2, 5, -1, -2, 32767, -32768};
    static constexpr uint32_t kUseValues[] = {0u, 1u, 2u, 3u, 10u, 0x7fffffffu, 0x80000000u, 0xfffffffeu};

    alignas(16) uint8_t faceBuf[sizeof(cTSPersonITS)]{};
    void *const personFaceVtPtr = gPersonFaceVt;
    std::memcpy(faceBuf, &personFaceVtPtr, sizeof(personFaceVtPtr));
    auto *const face = reinterpret_cast<OurFace *>(faceBuf);

    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed ^ 0x51c530u);

        const int16_t myRow16 = PickOf(rng, kSimRows);
        gSimRowReturn = Dirty16(rng, myRow16);
        const uint32_t myRow = static_cast<uint32_t>(static_cast<int32_t>(myRow16));

        const bool isNull = Chance(rng, 16);
        const bool multiTile = Chance(rng, 2);

        FakeAttrDef attr{gAttrDefVt, 1, {}, 0};
        for (int i = 0; i < 6; ++i) {
            const uint32_t base = Chance(rng, 3) ? 0u : 1u;
            attr.flagsSeq.push_back((rng() & 0xfffffffeu) | base);
        }

        const bool smallCounts = Chance(rng, 2);
        const uint32_t sharedOther = static_cast<uint32_t>(static_cast<int32_t>(PickOf(rng, kSimRows)));
        FakeRelTable rels[4]{};
        for (uint32_t r = 0; r < 4; ++r) {
            rels[r].vt = gRelVt;
            rels[r].id = r + 1;
            const uint32_t nRows = Pick(rng, 5);
            for (uint32_t k = 0; k < nRows; ++k) {
                uint32_t rowKey;
                if (k == 0 && Chance(rng, 2)) rowKey = myRow;
                else if (k == 1 && Chance(rng, 2)) rowKey = sharedOther;
                else rowKey = static_cast<uint32_t>(static_cast<int32_t>(PickOf(rng, kSimRows)));
                if (rels[r].rows.count(rowKey)) continue;
                const uint32_t colCount = (smallCounts && Chance(rng, 2)) ? 2u : Pick(rng, 4); // 0, 1, 2, 3
                const uint32_t val = smallCounts ? Pick(rng, 6) : PickOf(rng, kUseValues);
                rels[r].rows[rowKey] = {colCount, val};
                rels[r].order.push_back(rowKey);
            }
        }

        FakeObjInfo linkedInfo{gObjInfoVt, 2, nullptr, &attr};
        FakeObjInfo rootInfo{gObjInfoVt, 1, &linkedInfo, &attr};

        FakeOwnerObj parts[4]{};
        FakeHost hosts[4]{};
        const uint32_t nHosts = Pick(rng, 5); // 0..4
        for (uint32_t h = 0; h < nHosts; ++h) {
            parts[h].vt = gOwnerObjVt;
            parts[h].id = 10 + h;
            parts[h].useCounters = Chance(rng, 5) ? nullptr : &rels[h];
            hosts[h] = {gHostVt, 20 + h, (h + 1 < nHosts) ? &hosts[h + 1] : nullptr, &parts[h]};
        }

        FakeTracker tracker{gTrackerVt, 30, 2, nHosts > 0 ? &hosts[0] : nullptr};
        const uint8_t qiOk = Chance(rng, 6) ? 0u : static_cast<uint8_t>(1 + Pick(rng, 255));
        const uint32_t qiWord = Dirty8(rng, qiOk) | (qiOk == 0 && Chance(rng, 2) ? 0x100u : 0u);

        FakeOwnerObj obj{};
        obj.vt = gOwnerObjVt;
        obj.id = 1;
        obj.forwardsReturn = Dirty8(rng, multiTile ? static_cast<uint8_t>(1 + Pick(rng, 255)) : 0u);
        obj.qiReturn = qiWord;
        obj.tracker = &tracker;
        obj.attrTable = &attr;
        obj.info = &rootInfo;
        obj.useCounters = Chance(rng, 5) ? nullptr : &rels[0];

        void *const arg = isNull ? nullptr : &obj;

        attr.cursor = 0;
        tracker.refs = 2;
        Trace tA;
        gTrace = &tA;
        const bool rA = (orig(faceBuf, arg) & 0xffu) != 0;
        const int32_t refsA = tracker.refs;

        attr.cursor = 0;
        tracker.refs = 2;
        Trace tB;
        gTrace = &tB;
        const bool rB = face->IsPrimaryOwnerOf(reinterpret_cast<ifaces::cTSObject *>(arg));
        const int32_t refsB = tracker.refs;
        gTrace = nullptr;

        ++ctx.cases;
        if (rA != rB || refsA != refsB || tA.words != tB.words) {
            ctx.Fail("IsPrimaryOwnerOf seed %u: r=(%d,%d) refs=(%d,%d) trace=(%zu,%zu)", seed, rA, rB, refsA, refsB,
                     tA.words.size(), tB.words.size());
        }
    }
}

// ============================================================================
// 3. cTSPersonITS::GetInteractionFactor (0x517b90, cITSPerson slot 78)
// ============================================================================

struct FakeTTABEntry {
    void **vt;
    uint32_t id;
    uint32_t indexVal;
    uint32_t canJoinRet;
    uint32_t furiousRet;
};

uint32_t __fastcall Entry_GetIndex(FakeTTABEntry *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x308u);
        gTrace->Push(self->id);
        gTrace->Push(self->indexVal & 0xffffu);
    }
    return self->indexVal;
}

uint32_t __fastcall Entry_GetCanJoin(FakeTTABEntry *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x30eu);
        gTrace->Push(self->id);
        gTrace->Push(self->canJoinRet & 0xffu);
    }
    return self->canJoinRet;
}

uint32_t __fastcall Entry_GetPreferredByFurious(FakeTTABEntry *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x319u);
        gTrace->Push(self->id);
        gTrace->Push(self->furiousRet & 0xffu);
    }
    return self->furiousRet;
}

void *gEntryVt[32]{};
const bool gEntryVtInit = [] {
    gEntryVt[8] = reinterpret_cast<void *>(&Entry_GetIndex);
    gEntryVt[14] = reinterpret_cast<void *>(&Entry_GetCanJoin);
    gEntryVt[25] = reinterpret_cast<void *>(&Entry_GetPreferredByFurious);
    return true;
}();

struct FakeInteraction {
    void **vt;
    uint32_t id;
    FakeTTABEntry *entry;
};

void *__fastcall Inter_GetTableEntry(FakeInteraction *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x324u);
        gTrace->Push(self->id);
        gTrace->Push(self->entry ? self->entry->id : 0u);
    }
    return self->entry;
}

void *gInterVt[32]{};
const bool gInterVtInit = [] {
    gInterVt[24] = reinterpret_cast<void *>(&Inter_GetTableEntry);
    return true;
}();

struct FakeTargetPerson {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t simRowRet;
};

uint32_t __fastcall TargetPerson_Release(FakeTargetPerson *self, void *)
{
    --self->refs;
    if (gTrace) {
        gTrace->Push(0x332u);
        gTrace->Push(self->id);
        gTrace->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

uint32_t __fastcall TargetPerson_GetSimRow(FakeTargetPerson *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x339u);
        gTrace->Push(self->id);
        gTrace->Push(self->simRowRet & 0xffffu);
    }
    return self->simRowRet;
}

void *gTargetPersonVt[64]{};
const bool gTargetPersonVtInit = [] {
    gTargetPersonVt[2] = reinterpret_cast<void *>(&TargetPerson_Release);
    gTargetPersonVt[57] = reinterpret_cast<void *>(&TargetPerson_GetSimRow);
    return true;
}();

struct FakeStackObj {
    void **vt;
    uint32_t id;
    uint32_t availRet;
    uint32_t qiRet;
    FakeTargetPerson *targetPerson;
    nTSWorld::WorldPoint pos;
    uint32_t objIdRet;
    uint32_t ownerRoomRet;
};

uint32_t __fastcall StackObj_QI(FakeStackObj *self, void *, uint32_t iid, void **out)
{
    if (gTrace) {
        gTrace->Push(0x340u);
        gTrace->Push(self->id);
        gTrace->Push(iid);
        gTrace->Push(self->qiRet & 0xffu);
    }
    if ((self->qiRet & 0xffu) != 0 && self->targetPerson) {
        ++self->targetPerson->refs;
        *out = self->targetPerson;
    } else if (self->targetPerson && (self->qiRet & 0x100u) != 0) {
        ++self->targetPerson->refs;
        *out = self->targetPerson;
    }
    return self->qiRet;
}

void *__fastcall StackObj_GetDefKey(FakeStackObj *self, void *, nTSWorld::WorldPoint *out)
{
    *out = self->pos;
    if (gTrace) {
        gTrace->Push(0x342u);
        gTrace->Push(self->id);
    }
    return out;
}

uint32_t __fastcall StackObj_GetObjectId(FakeStackObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x347u);
        gTrace->Push(self->id);
        gTrace->Push(self->objIdRet & 0xffffu);
    }
    return self->objIdRet;
}

uint32_t __fastcall StackObj_GetOwnerId(FakeStackObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x348u);
        gTrace->Push(self->id);
        gTrace->Push(self->ownerRoomRet & 0xffffu);
    }
    return self->ownerRoomRet;
}

uint32_t __fastcall StackObj_IsAvailable(FakeStackObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x34cu);
        gTrace->Push(self->id);
        gTrace->Push(self->availRet & 0xffu);
    }
    return self->availRet;
}

void *gStackObjVt[200]{};
const bool gStackObjVtInit = [] {
    gStackObjVt[0] = reinterpret_cast<void *>(&StackObj_QI);
    gStackObjVt[42] = reinterpret_cast<void *>(&StackObj_GetDefKey);
    gStackObjVt[47] = reinterpret_cast<void *>(&StackObj_GetObjectId);
    gStackObjVt[131] = reinterpret_cast<void *>(&StackObj_GetOwnerId);
    gStackObjVt[188] = reinterpret_cast<void *>(&StackObj_IsAvailable);
    return true;
}();

// RAII owner for just the Slice 11a containers inside a raw cTSPersonITS buffer.
struct BiasPersonHolder {
    alignas(16) uint8_t raw[sizeof(cTSPersonITS)]{};
    OurFace *face = nullptr;

    BiasPersonHolder()
    {
        void *const vtPtr = gPersonFaceVt;
        std::memcpy(raw, &vtPtr, sizeof(vtPtr));
        face = reinterpret_cast<OurFace *>(raw);
        ::new (&face->mAutonomyBiasRegions) std::vector<AutonomyBiasRegion>();
        ::new (&face->mGroupJoinMembers) std::map<std::pair<int16_t, int16_t>, std::set<int16_t>>();
        ::new (&face->mFuriousSimRows) std::set<int16_t>();
        face->mGroupLeaderSimRow = 0;
    }
    ~BiasPersonHolder()
    {
        face->mFuriousSimRows.~set();
        face->mGroupJoinMembers.~map();
        face->mAutonomyBiasRegions.~vector();
    }
    BiasPersonHolder(const BiasPersonHolder &) = delete;
    BiasPersonHolder &operator=(const BiasPersonHolder &) = delete;
};

DIFF_TEST(TSPerson11_GetInteractionFactor, 0x517b90)
{
    shape::CodePatch patchNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624, shape::CodeOf(&GameDeleteSized)};
    const auto orig = ctx.Original<float(__thiscall *)(void *, void *, void *)>(0x517b90);

    ScopedGlobal<int32_t> saveDeact(ts2_rva_10dac4c);
    ScopedGlobal<uint32_t> saveFeat(ts2_rva_1014408);
    ScopedGlobal<float> savePosExp(ts2_rva_1014534);
    ScopedGlobal<float> saveNegExp(ts2_rva_1014538);
    ScopedGlobal<float> saveFur(ts2_rva_1014554);
    ScopedGlobal<float> saveLeadJoin(ts2_rva_1014558);
    ScopedGlobal<float> saveMemJoin(ts2_rva_101455c);
    ScopedGlobal<float> saveJoinMem(ts2_rva_1014560);
    ScopedGlobal<float> saveJoinLead(ts2_rva_1014564);

    static constexpr int16_t kRows[] = {-3, -1, 0, 1, 2, 5, 10};
    static constexpr float kCoords[] = {-5.0f, 0.0f, 1.0f, 2.5f, 4.0f, 10.0f};
    static constexpr float kWeights[] = {-50.0f, -20.0f, -2.5f, -0.5f, 0.0f, 0.5f, 1.5f, 4.0f};
    static constexpr float kRadii[] = {0.0f, 1.0f, 2.5f, 4.0f, 8.0f};
    static constexpr float kTunings[] = {0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f};

    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed ^ 0x517b90u);

        ts2_rva_10dac4c = Chance(rng, 10) ? static_cast<int32_t>(1 + Pick(rng, 3)) : 0;
        ts2_rva_1014408 = Chance(rng, 10) ? (rng() & ~4u) : (rng() | 4u);
        ts2_rva_1014534 = PickOf(rng, kTunings);
        ts2_rva_1014538 = PickOf(rng, kTunings);
        ts2_rva_1014554 = PickOf(rng, kTunings);
        ts2_rva_1014558 = PickOf(rng, kTunings);
        ts2_rva_101455c = PickOf(rng, kTunings);
        ts2_rva_1014560 = PickOf(rng, kTunings);
        ts2_rva_1014564 = PickOf(rng, kTunings);

        BiasPersonHolder holderA;
        BiasPersonHolder holderB;

        const int16_t myRow = PickOf(rng, kRows);
        gSimRowReturn = Dirty16(rng, myRow);
        const int16_t leaderRow = Chance(rng, 4) ? 0 : PickOf(rng, kRows);
        holderA.face->mGroupLeaderSimRow = leaderRow;
        holderB.face->mGroupLeaderSimRow = leaderRow;

        const int16_t targetRow16 = PickOf(rng, kRows);
        const nTSWorld::WorldPoint stackPos = {PickOf(rng, kCoords), PickOf(rng, kCoords),
                                               static_cast<int32_t>(Pick(rng, 3)) - 1};
        const int16_t stackRoom16 = static_cast<int16_t>(Pick(rng, 3));

        const uint32_t numFurious = Pick(rng, 4);
        for (uint32_t i = 0; i < numFurious; ++i) {
            const int16_t r = (i == 0 && Chance(rng, 2)) ? targetRow16 : PickOf(rng, kRows);
            holderA.face->mFuriousSimRows.insert(r);
            holderB.face->mFuriousSimRows.insert(r);
        }

        const int16_t entryIndex16 = PickOf(rng, kRows);
        const int16_t objId16 = PickOf(rng, kRows);

        const uint32_t numJoinEntries = Pick(rng, 4);
        for (uint32_t i = 0; i < numJoinEntries; ++i) {
            const std::pair<int16_t, int16_t> key =
                (i == 0 && Chance(rng, 2)) ? std::pair<int16_t, int16_t>{objId16, entryIndex16}
                                           : std::pair<int16_t, int16_t>{PickOf(rng, kRows), PickOf(rng, kRows)};
            const uint32_t numParticipants = Pick(rng, 4);
            std::set<int16_t> members;
            for (uint32_t p = 0; p < numParticipants; ++p) members.insert(PickOf(rng, kRows));
            if (i == 0 && leaderRow != 0 && Chance(rng, 2)) members.insert(leaderRow);
            holderA.face->mGroupJoinMembers[key] = members;
            holderB.face->mGroupJoinMembers[key] = members;
        }

        const uint32_t numRegions = Pick(rng, 6);
        for (uint32_t i = 0; i < numRegions; ++i) {
            float rInner = PickOf(rng, kRadii);
            float rOuter = PickOf(rng, kRadii);
            if (rOuter < rInner) std::swap(rInner, rOuter);
            if (Chance(rng, 5)) rOuter = rInner; // zero-width band edge case
            const bool targetRegion = (i == 0 && Chance(rng, 2));
            AutonomyBiasRegion reg{};
            reg.mX = targetRegion ? stackPos.x : PickOf(rng, kCoords);
            reg.mY = targetRegion ? stackPos.y : PickOf(rng, kCoords);
            reg.mLevel = targetRegion ? stackPos.level : static_cast<int32_t>(Pick(rng, 3)) - 1;
            reg.mRoomId = targetRegion ? stackRoom16 : static_cast<int16_t>(Pick(rng, 3));
            reg.mWeight = PickOf(rng, kWeights);
            reg.mInnerRadius = targetRegion ? 2.0f : rInner;
            reg.mOuterRadius = targetRegion ? 4.0f : rOuter;
            reg.mFlags = Pick(rng, 4);
            holderA.face->mAutonomyBiasRegions.push_back(reg);
            holderB.face->mAutonomyBiasRegions.push_back(reg);
        }

        FakeTTABEntry entry{};
        entry.vt = gEntryVt;
        entry.id = 1;
        entry.indexVal = Dirty16(rng, entryIndex16);
        entry.canJoinRet = Dirty8(rng, Chance(rng, 2) ? static_cast<uint8_t>(1 + Pick(rng, 255)) : 0u);
        entry.furiousRet = Dirty8(rng, Chance(rng, 2) ? static_cast<uint8_t>(1 + Pick(rng, 255)) : 0u);

        FakeInteraction inter{};
        inter.vt = gInterVt;
        inter.id = 1;
        inter.entry = Chance(rng, 6) ? nullptr : &entry;

        FakeTargetPerson targetPerson{gTargetPersonVt, 1, 2, Dirty16(rng, targetRow16)};
        const uint8_t qiOk = Chance(rng, 3) ? 0u : static_cast<uint8_t>(1 + Pick(rng, 255));

        FakeStackObj stackObj{};
        stackObj.vt = gStackObjVt;
        stackObj.id = 1;
        stackObj.availRet = Dirty8(rng, Chance(rng, 8) ? 0u : static_cast<uint8_t>(1 + Pick(rng, 255)));
        stackObj.qiRet = Dirty8(rng, qiOk) | (qiOk == 0 && Chance(rng, 2) ? 0x100u : 0u);
        stackObj.targetPerson = &targetPerson;
        stackObj.pos = stackPos;
        stackObj.objIdRet = Dirty16(rng, objId16);
        stackObj.ownerRoomRet = Dirty16(rng, stackRoom16);

        void *const stackArg = Chance(rng, 16) ? nullptr : &stackObj;
        void *const interArg = Chance(rng, 6) ? nullptr : &inter;

        targetPerson.refs = 2;
        Trace tA;
        gTrace = &tA;
        const float rA = orig(holderA.raw, stackArg, interArg);
        const int32_t refsA = targetPerson.refs;

        targetPerson.refs = 2;
        Trace tB;
        gTrace = &tB;
        const float rB = holderB.face->GetInteractionFactor(reinterpret_cast<ifaces::cTSObject *>(stackArg),
                                                            reinterpret_cast<cITSInteraction *>(interArg));
        const int32_t refsB = targetPerson.refs;
        gTrace = nullptr;

        ++ctx.cases;
        if (std::bit_cast<uint32_t>(rA) != std::bit_cast<uint32_t>(rB)) {
            ctx.Fail("GetInteractionFactor seed %u: float mismatch orig=%g (%#x) ours=%g (%#x)", seed, rA,
                     std::bit_cast<uint32_t>(rA), rB, std::bit_cast<uint32_t>(rB));
        }
        if (refsA != refsB || tA.words != tB.words ||
            holderA.face->mGroupJoinMembers != holderB.face->mGroupJoinMembers) {
            ctx.Fail("GetInteractionFactor seed %u: side-effect mismatch refs=(%d,%d) trace=(%zu,%zu) map=(%zu,%zu)",
                     seed, refsA, refsB, tA.words.size(), tB.words.size(), holderA.face->mGroupJoinMembers.size(),
                     holderB.face->mGroupJoinMembers.size());
        }
    }
}

// ============================================================================
// 4. cTSPerson::CollectReachableRooms (0x517030, primary slot 367)
// ============================================================================

struct PortalPtrHashT {
    size_t operator()(const cRZAutoRefCount<ifaces::cTSObject> &entry) const noexcept
    {
        return reinterpret_cast<uintptr_t>(entry.Get());
    }
};
struct PortalPtrEqualT {
    bool operator()(const cRZAutoRefCount<ifaces::cTSObject> &a,
                    const cRZAutoRefCount<ifaces::cTSObject> &b) const noexcept
    {
        return a.Get() == b.Get();
    }
};
using TestPortalSet =
    std::unordered_set<cRZAutoRefCount<ifaces::cTSObject>, PortalPtrHashT, PortalPtrEqualT,
                       GZServiceAllocator<cRZAutoRefCount<ifaces::cTSObject>>>;

struct FakeFnTable {
    void **vt;
    uint32_t id;
    uint32_t falseTreeId;
};

uint32_t __fastcall FnTable_GetFalseTreeId(FakeFnTable *self, void *, uint32_t index)
{
    if (gTrace) {
        gTrace->Push(0x409u);
        gTrace->Push(self->id);
        gTrace->Push(index);
        gTrace->Push(self->falseTreeId & 0xffffu);
    }
    return self->falseTreeId;
}

void *gFnTableVt[16]{};
const bool gFnTableVtInit = [] {
    gFnTableVt[9] = reinterpret_cast<void *>(&FnTable_GetFalseTreeId);
    return true;
}();

struct FakePortalObj;
struct FakePortalHost {
    void **vt;
    uint32_t id;
    FakePortalObj *mainObj;
};

void *__fastcall PortalHost_GetMain(FakePortalHost *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x41bu);
        gTrace->Push(self->id);
    }
    return self->mainObj;
}

void *gPortalHostVt[16]{};
const bool gPortalHostVtInit = [] {
    gPortalHostVt[11] = reinterpret_cast<void *>(&PortalHost_GetMain);
    return true;
}();

struct FakePortalTracker {
    void **vt;
    uint32_t id;
    int32_t refs;
    FakePortalHost *host;
};

uint32_t __fastcall PortalTracker_Release(FakePortalTracker *self, void *)
{
    --self->refs;
    if (gTrace) {
        gTrace->Push(0x422u);
        gTrace->Push(self->id);
        gTrace->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

void *__fastcall PortalTracker_GetHost(FakePortalTracker *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x426u);
        gTrace->Push(self->id);
        gTrace->Push(self->host ? self->host->id : 0u);
    }
    return self->host;
}

void *gPortalTrackerVt[12]{};
const bool gPortalTrackerVtInit = [] {
    gPortalTrackerVt[2] = reinterpret_cast<void *>(&PortalTracker_Release);
    gPortalTrackerVt[6] = reinterpret_cast<void *>(&PortalTracker_GetHost);
    return true;
}();

struct FakePortalObj {
    void **vt;
    uint32_t id;
    int32_t refs;
    int32_t kind;
    uint32_t objectIdRet;
    uint32_t ownerRoomRet;
    uint32_t ownerRoomRet2; // returned on second GetOwnerId call
    uint32_t ownerCalls;
    uint32_t forwardsRet;
    uint32_t wallDoorRet;
    uint16_t pairA;
    uint16_t pairB;
    uint16_t bfsPairA;
    uint16_t bfsPairB;
    uint32_t pairCalls;
    uint32_t qiRet;
    FakePortalTracker *tracker;
    uint32_t attr16;
    uint16_t namedObjA;
    uint16_t namedSlotA;
    uint16_t namedObjB;
    uint16_t namedSlotB;
    FakeFnTable *fnTable;
    uint32_t categoryRet;
    uint32_t treeOwnerTag;
};

uint32_t __fastcall PortalObj_QI(FakePortalObj *self, void *, uint32_t iid, void **out)
{
    if (gTrace) {
        gTrace->Push(0x430u);
        gTrace->Push(self->id);
        gTrace->Push(iid);
        gTrace->Push(self->qiRet & 0xffu);
    }
    if ((self->qiRet & 0xffu) != 0 && self->tracker) {
        ++self->tracker->refs;
        *out = self->tracker;
    } else if (self->tracker && (self->qiRet & 0x100u) != 0) {
        ++self->tracker->refs;
        *out = self->tracker;
    }
    return self->qiRet;
}

uint32_t __fastcall PortalObj_AddRef(FakePortalObj *self, void *)
{
    ++self->refs;
    if (gTrace) {
        gTrace->Push(0x431u);
        gTrace->Push(self->id);
    }
    return static_cast<uint32_t>(self->refs);
}

uint32_t __fastcall PortalObj_Release(FakePortalObj *self, void *)
{
    --self->refs;
    if (gTrace) {
        gTrace->Push(0x432u);
        gTrace->Push(self->id);
    }
    return static_cast<uint32_t>(self->refs);
}

uint32_t __fastcall PortalObj_GetAttr(FakePortalObj *self, void *, uint32_t index)
{
    if (gTrace) {
        gTrace->Push(0x43du);
        gTrace->Push(self->id);
        gTrace->Push(index);
        gTrace->Push(self->attr16);
    }
    return self->attr16;
}

uint32_t __fastcall PortalObj_GetCategory(FakePortalObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x444u);
        gTrace->Push(self->id);
        gTrace->Push(self->categoryRet & 0xffffu);
    }
    return self->categoryRet;
}

uint32_t __fastcall PortalObj_GetObjectId(FakePortalObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x447u);
        gTrace->Push(self->id);
        gTrace->Push(self->objectIdRet & 0xffffu);
    }
    return self->objectIdRet;
}

void *__fastcall PortalObj_GetTreeOwner(FakePortalObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x459u);
        gTrace->Push(self->id);
        gTrace->Push(self->treeOwnerTag);
    }
    return reinterpret_cast<void *>(uintptr_t(0x10000u + self->treeOwnerTag * 0x10u));
}

void *__fastcall PortalObj_GetFnTable(FakePortalObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x45bu);
        gTrace->Push(self->id);
    }
    return self->fnTable;
}

int32_t __fastcall PortalObj_ObjectKind(FakePortalObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x462u);
        gTrace->Push(self->id);
        gTrace->Push(static_cast<uint32_t>(self->kind));
    }
    return self->kind;
}

uint32_t __fastcall PortalObj_Forwards(FakePortalObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x468u);
        gTrace->Push(self->id);
        gTrace->Push(self->forwardsRet & 0xffu);
    }
    return self->forwardsRet;
}

uint32_t __fastcall PortalObj_GetOwnerId(FakePortalObj *self, void *)
{
    const uint32_t r = (self->ownerCalls++ == 0) ? self->ownerRoomRet : self->ownerRoomRet2;
    if (gTrace) {
        gTrace->Push(0x483u);
        gTrace->Push(self->id);
        gTrace->Push(r & 0xffffu);
    }
    return r;
}

uint32_t __fastcall PortalObj_RefreshPair(FakePortalObj *self, void *, uint16_t *first, uint16_t *second)
{
    if (self->pairCalls++ == 0) {
        *first = self->pairA;
        *second = self->pairB;
    } else {
        *first = self->bfsPairA;
        *second = self->bfsPairB;
    }
    if (gTrace) {
        gTrace->Push(0x4e5u);
        gTrace->Push(self->id);
        gTrace->Push(*first);
        gTrace->Push(*second);
    }
    return 1u;
}

uint32_t __fastcall PortalObj_FindNamedPair(FakePortalObj *self, void *, uint16_t roomA, uint16_t roomB,
                                            uint16_t *outObjA, uint16_t *outSlotA, uint16_t *outObjB, uint16_t *outSlotB)
{
    *outObjA = self->namedObjA;
    *outSlotA = self->namedSlotA;
    *outObjB = self->namedObjB;
    *outSlotB = self->namedSlotB;
    if (gTrace) {
        gTrace->Push(0x4e6u);
        gTrace->Push(self->id);
        gTrace->Push(roomA);
        gTrace->Push(roomB);
    }
    return 1u;
}

uint32_t __fastcall PortalObj_IsWallDoor(FakePortalObj *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x535u);
        gTrace->Push(self->id);
        gTrace->Push(self->wallDoorRet & 0xffu);
    }
    return self->wallDoorRet;
}

void *gPortalObjVt[320]{};
const bool gPortalObjVtInit = [] {
    gPortalObjVt[0] = reinterpret_cast<void *>(&PortalObj_QI);
    gPortalObjVt[1] = reinterpret_cast<void *>(&PortalObj_AddRef);
    gPortalObjVt[2] = reinterpret_cast<void *>(&PortalObj_Release);
    gPortalObjVt[13] = reinterpret_cast<void *>(&PortalObj_GetAttr);
    gPortalObjVt[36] = reinterpret_cast<void *>(&PortalObj_GetCategory);
    gPortalObjVt[47] = reinterpret_cast<void *>(&PortalObj_GetObjectId);
    gPortalObjVt[89] = reinterpret_cast<void *>(&PortalObj_GetTreeOwner);
    gPortalObjVt[91] = reinterpret_cast<void *>(&PortalObj_GetFnTable);
    gPortalObjVt[98] = reinterpret_cast<void *>(&PortalObj_ObjectKind);
    gPortalObjVt[104] = reinterpret_cast<void *>(&PortalObj_Forwards);
    gPortalObjVt[131] = reinterpret_cast<void *>(&PortalObj_GetOwnerId);
    gPortalObjVt[229] = reinterpret_cast<void *>(&PortalObj_RefreshPair);
    gPortalObjVt[230] = reinterpret_cast<void *>(&PortalObj_FindNamedPair);
    gPortalObjVt[309] = reinterpret_cast<void *>(&PortalObj_IsWallDoor);
    return true;
}();

struct FakeObjectModule {
    void **vt;
    TestPortalSet *portalSet;
};

const TestPortalSet *__fastcall ObjMod_GetGroupSet(FakeObjectModule *self, void *, uint32_t group)
{
    if (gTrace) {
        gTrace->Push(0x4f0u);
        gTrace->Push(group);
    }
    return self->portalSet;
}

void *gObjModVt[40]{};
const bool gObjModVtInit = [] {
    gObjModVt[32] = reinterpret_cast<void *>(&ObjMod_GetGroupSet);
    return true;
}();

struct FakePartitions {
    void **vt;
    std::map<int16_t, nTSWorld::RoomIdSet> adj;
    nTSWorld::RoomIdSet empty;
};

const nTSWorld::RoomIdSet *__fastcall Part_AdjacentRooms(FakePartitions *self, void *, int16_t room)
{
    if (gTrace) {
        gTrace->Push(0x4f5u);
        gTrace->Push(static_cast<uint16_t>(room));
    }
    const auto it = self->adj.find(room);
    return (it != self->adj.end()) ? &it->second : &self->empty;
}

void *gPartVt[90]{};
const bool gPartVtInit = [] {
    gPartVt[85] = reinterpret_cast<void *>(&Part_AdjacentRooms);
    return true;
}();

struct FakeWorldDB {
    void **vt;
    int32_t refs;
    FakePartitions *partitions;
};

uint32_t __fastcall WorldDB_Release(FakeWorldDB *self, void *)
{
    --self->refs;
    if (gTrace) {
        gTrace->Push(0x4f8u);
        gTrace->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

void *__fastcall WorldDB_GetPartitions(FakeWorldDB *self, void *)
{
    if (gTrace) {
        gTrace->Push(0x4f9u);
        gTrace->Push(self->partitions ? 1u : 0u);
    }
    return self->partitions;
}

void *gWorldDBVt[48]{};
const bool gWorldDBVtInit = [] {
    gWorldDBVt[2] = reinterpret_cast<void *>(&WorldDB_Release);
    gWorldDBVt[39] = reinterpret_cast<void *>(&WorldDB_GetPartitions);
    return true;
}();

struct FakePersonPrimary {
    void **vt;
    FakeObjectModule *module;
    std::vector<uint32_t> runTreeSeq;
    size_t runTreeCursor;
};

void *__fastcall PersonPrim_GetObjectModule(FakePersonPrimary *self, void *)
{
    if (gTrace) gTrace->Push(0x4fau);
    return self->module;
}

uint32_t __fastcall PersonPrim_RunTree(FakePersonPrimary *self, void *, void *owner, uint32_t subjectId, uint32_t treeId,
                                       uint16_t *args, uint32_t result, uint32_t flag, uint8_t keepTemps)
{
    const uint32_t ret = self->runTreeSeq.empty()
                             ? 1u
                             : self->runTreeSeq[self->runTreeCursor < self->runTreeSeq.size()
                                                    ? self->runTreeCursor++
                                                    : self->runTreeSeq.size() - 1];
    if (gTrace) {
        gTrace->Push(0x4fbu);
        gTrace->Push(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(owner)));
        gTrace->Push(subjectId);
        // Narrowing: original stores `mov word ptr [ebp+0xc], ax` and pushes uninitialised upper 16 bits.
        gTrace->Push(treeId & 0xffffu);
        for (int i = 0; i < 9; ++i) gTrace->Push(args[i]);
        gTrace->Push(result);
        gTrace->Push(flag);
        gTrace->Push(keepTemps);
        gTrace->Push(ret & 0xffu);
    }
    return ret;
}

void *gPersonPrimVt[250]{};
const bool gPersonPrimVtInit = [] {
    gPersonPrimVt[63] = reinterpret_cast<void *>(&PersonPrim_GetObjectModule);
    gPersonPrimVt[240] = reinterpret_cast<void *>(&PersonPrim_RunTree);
    return true;
}();

std::vector<int32_t> SortedRooms(const ReachableRoomSet &rooms)
{
    std::vector<int32_t> out(rooms.begin(), rooms.end());
    std::sort(out.begin(), out.end());
    return out;
}

DIFF_TEST(TSPerson11_CollectReachableRooms, 0x517030)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch patchNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624, shape::CodeOf(&GameDeleteSized)};
    const auto orig = ctx.Original<uint32_t(__thiscall *)(void *, ReachableRoomSet *, int32_t)>(0x517030);

    ScopedGlobal<void *> saveWorldDb(ts2_rva_10cc45c);

    static constexpr int16_t kRooms[] = {-1, 0, 1, 2, 3, 4, 5, -2};
    static constexpr int32_t kKinds[] = {0, 2, 8, 10, 12};

    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed ^ 0x517030u);

        FakePartitions parts{gPartVt, {}, {}};
        for (int16_t r : kRooms) {
            if (r == -1) continue;
            nTSWorld::RoomIdSet &set = parts.adj[r];
            const uint32_t n = Pick(rng, 4);
            for (uint32_t i = 0; i < n; ++i) set.insert(PickOf(rng, kRooms));
        }

        FakeWorldDB worldDb{gWorldDBVt, 3, Chance(rng, 8) ? nullptr : &parts};
        const uint32_t dbMode = Pick(rng, 4); // 0: cached, 1: lazy->valid, 2: lazy->null, 3: cached nullptr partitions
        if (dbMode == 3) worldDb.partitions = nullptr;

        // Wire framework slot 5 (GetSystemService) for lazy worldDb lookup.
        svcfx::ResetAll();
        svcfx::Obj &fw = svcfx::gObjs[svcfx::gFrameworkIndex];
        fw.Set(5, "ddp", 1u, [](svcfx::Obj *self, uint32_t *args) -> uint32_t {
            if (gTrace) {
                gTrace->Push(0x4fcu);
                gTrace->Push(args[0]);
                gTrace->Push(args[1]);
            }
            auto *const db = reinterpret_cast<FakeWorldDB *>(uintptr_t(self->value[0]));
            void *const outAddr = reinterpret_cast<void *>(uintptr_t(args[2]));
            if (db) {
                ++db->refs;
                void *const dbPtr = db;
                std::memcpy(outAddr, &dbPtr, sizeof(dbPtr));
                return 1u;
            }
            void *const nullPtr = nullptr;
            std::memcpy(outAddr, &nullPtr, sizeof(nullPtr));
            return 0u;
        });
        fw.value[0] = (dbMode == 1) ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&worldDb)) : 0u;

        // Build 0..6 portals (plus separate lead objects for multi-tile cases).
        FakeFnTable fnTables[6]{};
        FakePortalObj leadObjs[6]{};
        FakePortalHost hosts[6]{};
        FakePortalTracker trackers[6]{};
        FakePortalObj portals[6]{};

        const uint32_t numPortals = Pick(rng, 7);
        TestPortalSet sourceSet;
        for (uint32_t i = 0; i < numPortals; ++i) {
            fnTables[i] = {gFnTableVt, i + 1, Dirty16(rng, static_cast<int16_t>(0x1000 + Pick(rng, 20)))};

            leadObjs[i].vt = gPortalObjVt;
            leadObjs[i].id = 100 + i;
            leadObjs[i].refs = 2;
            leadObjs[i].attr16 = (rng() & ~4u) | (Chance(rng, 2) ? 4u : 0u);
            leadObjs[i].namedObjA = static_cast<uint16_t>(10 + Pick(rng, 50));
            leadObjs[i].namedSlotA = static_cast<uint16_t>(Pick(rng, 8));
            leadObjs[i].namedObjB = static_cast<uint16_t>(60 + Pick(rng, 50));
            leadObjs[i].namedSlotB = static_cast<uint16_t>(Pick(rng, 8));

            hosts[i] = {gPortalHostVt, 200 + i, &leadObjs[i]};
            trackers[i] = {gPortalTrackerVt, 300 + i, 2, &hosts[i]};

            const uint16_t pA = static_cast<uint16_t>(PickOf(rng, kRooms));
            const uint16_t pB = static_cast<uint16_t>(PickOf(rng, kRooms));
            const bool changeBfsPair = Chance(rng, 6);
            const uint8_t qiOk = Chance(rng, 2) ? static_cast<uint8_t>(1 + Pick(rng, 255)) : 0u;

            portals[i].vt = gPortalObjVt;
            portals[i].id = i + 1;
            portals[i].refs = 2;
            portals[i].kind = PickOf(rng, kKinds);
            portals[i].objectIdRet = Dirty16(rng, static_cast<int16_t>(1 + Pick(rng, 5))); // allow duplicate IDs to test visitedPortalIds!
            portals[i].ownerRoomRet = Dirty16(rng, PickOf(rng, kRooms));
            portals[i].ownerRoomRet2 = Dirty16(rng, PickOf(rng, kRooms));
            portals[i].forwardsRet = Dirty8(rng, Chance(rng, 2) ? static_cast<uint8_t>(1 + Pick(rng, 255)) : 0u);
            portals[i].wallDoorRet = Dirty8(rng, Chance(rng, 2) ? static_cast<uint8_t>(1 + Pick(rng, 255)) : 0u);
            portals[i].pairA = pA;
            portals[i].pairB = pB;
            portals[i].bfsPairA = changeBfsPair ? static_cast<uint16_t>(PickOf(rng, kRooms)) : pA;
            portals[i].bfsPairB = changeBfsPair ? static_cast<uint16_t>(PickOf(rng, kRooms)) : pB;
            portals[i].qiRet = Dirty8(rng, qiOk) | (qiOk == 0 && Chance(rng, 2) ? 0x100u : 0u);
            portals[i].tracker = &trackers[i];
            portals[i].attr16 = (rng() & ~4u) | (Chance(rng, 2) ? 4u : 0u);
            portals[i].namedObjA = static_cast<uint16_t>(10 + Pick(rng, 50));
            portals[i].namedSlotA = static_cast<uint16_t>(Pick(rng, 8));
            portals[i].namedObjB = static_cast<uint16_t>(60 + Pick(rng, 50));
            portals[i].namedSlotB = static_cast<uint16_t>(Pick(rng, 8));
            portals[i].fnTable = &fnTables[i];
            portals[i].categoryRet = Dirty16(rng, static_cast<int16_t>(Pick(rng, 4) - 1));
            portals[i].treeOwnerTag = i + 1;

            // Insert into sourceSet (not traced during setup).
            sourceSet.insert(cRZAutoRefCount<ifaces::cTSObject>(reinterpret_cast<ifaces::cTSObject *>(&portals[i])));
        }

        FakeObjectModule mod{gObjModVt, &sourceSet};
        FakePersonPrimary person{gPersonPrimVt, &mod, {}, 0};
        for (int i = 0; i < 8; ++i) {
            person.runTreeSeq.push_back(Dirty8(rng, Chance(rng, 2) ? static_cast<uint8_t>(1 + Pick(rng, 255)) : 0u));
        }

        const int32_t startRoom = static_cast<int32_t>(PickOf(rng, kRooms));
        std::vector<int32_t> preRooms;
        const uint32_t nPre = Pick(rng, 3);
        for (uint32_t i = 0; i < nPre; ++i) preRooms.push_back(static_cast<int32_t>(PickOf(rng, kRooms)));

        auto resetState = [&] {
            for (uint32_t i = 0; i < numPortals; ++i) {
                portals[i].ownerCalls = 0;
                portals[i].pairCalls = 0;
                trackers[i].refs = 2;
            }
            person.runTreeCursor = 0;
            worldDb.refs = 3;
            ts2_rva_10cc45c = (dbMode == 0 || dbMode == 3) ? &worldDb : nullptr;
        };

        ReachableRoomSet outA;
        for (int32_t r : preRooms) outA.insert(r);
        resetState();
        std::vector<int32_t> prePortalRefs(numPortals);
        for (uint32_t i = 0; i < numPortals; ++i) prePortalRefs[i] = portals[i].refs;

        Trace tA;
        gTrace = &tA;
        const bool retA = (orig(&person, &outA, startRoom) & 0xffu) != 0;
        gTrace = nullptr;
        void *const dbAfterA = ts2_rva_10cc45c;
        const int32_t dbRefsA = worldDb.refs;
        std::vector<int32_t> postPortalRefsA(numPortals);
        std::vector<int32_t> postTrackerRefsA(numPortals);
        for (uint32_t i = 0; i < numPortals; ++i) {
            postPortalRefsA[i] = portals[i].refs;
            postTrackerRefsA[i] = trackers[i].refs;
        }

        ReachableRoomSet outB;
        for (int32_t r : preRooms) outB.insert(r);
        resetState();
        Trace tB;
        gTrace = &tB;
        const bool retB = reinterpret_cast<OurPerson *>(&person)->CollectReachableRooms(&outB, startRoom);
        gTrace = nullptr;
        void *const dbAfterB = ts2_rva_10cc45c;
        const int32_t dbRefsB = worldDb.refs;
        std::vector<int32_t> postPortalRefsB(numPortals);
        std::vector<int32_t> postTrackerRefsB(numPortals);
        for (uint32_t i = 0; i < numPortals; ++i) {
            postPortalRefsB[i] = portals[i].refs;
            postTrackerRefsB[i] = trackers[i].refs;
        }

        ++ctx.cases;
        if (retA != retB || SortedRooms(outA) != SortedRooms(outB) || dbAfterA != dbAfterB || dbRefsA != dbRefsB ||
            postPortalRefsA != prePortalRefs || postPortalRefsB != prePortalRefs ||
            postTrackerRefsA != postTrackerRefsB || tA.words != tB.words) {
            ctx.Fail("CollectReachableRooms seed %u: ret=(%d,%d) rooms=(%zu,%zu) db=(%p,%p) dbRefs=(%d,%d) trace=(%zu,%zu)",
                     seed, retA, retB, outA.size(), outB.size(), dbAfterA, dbAfterB, dbRefsA, dbRefsB, tA.words.size(),
                     tB.words.size());
        }
    }
}

} // namespace
